"""Host-side tests for the Pico MicroPython target, run under CPython."""

import asyncio
import base64
import hashlib
import json
import pathlib
import random
import sys
import time
import types
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).parent))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
import pico_fakes  # noqa: E402

pico_fakes.install()

import gen_pico_idle  # noqa: E402
import gen_pico_splash  # noqa: E402
import pico_samples as samples  # noqa: E402
from alabaster_screen import app as app_module  # noqa: E402
from alabaster_screen import boot as boot_module, derive, idle, moonraker  # noqa: E402
from alabaster_screen.app import AlabasterScreen  # noqa: E402
from alabaster_screen.boot import BOOT, BootScreen  # noqa: E402
from alabaster_screen.canvas import BLACK, STOCK, WHITE, Canvas, font, printable  # noqa: E402
from alabaster_screen.clock import Clock, TimeZone, duration, minutes  # noqa: E402
from alabaster_screen.console import HEAT, JOBS, MACHINE, NOW, ConsoleUi  # noqa: E402
from alabaster_screen.epaper import EpaperDisplay, _GRAY_WAVEFORM, _PARTIAL_WAVEFORM, partial_waveform  # noqa: E402
from alabaster_screen.glance import DETAILS, GlanceUi  # noqa: E402
from alabaster_screen.keys import CONFIRM, NEXT, PREVIOUS  # noqa: E402
from alabaster_screen.moonraker import MoonrakerSession, RpcError  # noqa: E402
from alabaster_screen.settings import IDLE_IMAGES, Settings  # noqa: E402
from alabaster_screen.state import Heater, Printer  # noqa: E402
from alabaster_screen.touch import SCROLL, SWIPE, TAP, Gesture, TouchController, to_canvas  # noqa: E402
from alabaster_screen.websocket import WebSocket, WebSocketClosed, _handshake, encode_frame  # noqa: E402
from alabaster_screen.widgets import wrap  # noqa: E402

NOW_MS = samples.NOW_MS

# Waveshare's partial-refresh LUT for this panel, as published in its example.
WAVESHARE_PARTIAL_LUT = bytes(
    [0x00, 0x40] + [0x00] * 10 + [0x80, 0x80] + [0x00] * 10 + [0x40, 0x40] + [0x00] * 10
    + [0x00, 0x80] + [0x00] * 10 + [0x00] * 12
    + [0x0A] + [0x00] * 6 + [0x01] + [0x00] * 6 + [0x01] + [0x00] * 6 + [0x00] * 7 * 9
    + [0x22] * 6 + [0x00] * 3
)


class RecordingCanvas(Canvas):
    """A canvas that also remembers every string it drew."""

    def __init__(self, rotation=0):
        super().__init__(rotation)
        self.texts = []

    def clear(self, color=WHITE):
        self.texts = []
        super().clear(color)

    def text(self, font_name, x, baseline, value, *args, **kwargs):
        self.texts.append(printable(value))
        return super().text(font_name, x, baseline, value, *args, **kwargs)

    def joined(self):
        return "\n".join(self.texts)


def run(coroutine):
    return asyncio.run(coroutine)


# Clock -------------------------------------------------------------------


class ClockTests(unittest.TestCase):
    def test_central_european_rule_switches_on_the_last_sundays(self):
        zone = TimeZone("CET-1CEST,M3.5.0,M10.5.0/3")
        # 2026-03-29 00:59:59 UTC is still winter time; one second later is summer.
        self.assertEqual(zone.offset(1774745999), 3600)
        self.assertEqual(zone.offset(1774746000), 7200)
        # 2026-10-25 00:59:59 UTC is summer time; at 01:00 UTC it ends.
        self.assertEqual(zone.offset(1792889999), 7200)
        self.assertEqual(zone.offset(1792890000), 3600)

    def test_southern_hemisphere_daylight_spans_new_year(self):
        zone = TimeZone("AEST-10AEDT,M10.1.0,M4.1.0/3")
        self.assertEqual(zone.offset(1767225600), 39600)  # 2026-01-01, summer
        self.assertEqual(zone.offset(1782864000), 36000)  # 2026-07-01, winter

    def test_zones_without_daylight_saving(self):
        self.assertEqual(TimeZone("UTC0").offset(0), 0)
        self.assertEqual(TimeZone("<+0530>-5:30").offset(0), 19800)

    def test_invalid_rules_are_refused(self):
        for rule in ("", "Oslo", "CET-1CEST", "CET-1CEST,J60,J300"):
            with self.assertRaises(ValueError, msg=rule):
                TimeZone(rule)

    def test_times_on_another_day_carry_the_weekday(self):
        clock = samples.FixedClock()
        self.assertEqual(clock.moment(samples.local_unix(14, 5)), "14:05")
        self.assertEqual(clock.moment(samples.local_unix(14, 5) + 86_400), "Fri 14:05")

    def test_an_unsynced_clock_has_no_time(self):
        self.assertIsNone(Clock("UTC0").now())

    def test_durations(self):
        self.assertEqual(duration(4320), "1h 12m")
        self.assertEqual(duration(59 * 60), "59m")
        self.assertEqual(duration(20), "<1m")
        self.assertEqual(minutes(240), "4 min")


# State and derived values ---------------------------------------------------


class StateTests(unittest.TestCase):
    def test_temperature_jitter_is_held_but_heating_shows_at_once(self):
        printer = samples.ready()
        heater = printer.thermals.heater("extruder")
        heater.update({"temperature": 240.0}, 0)
        heater.update({"temperature": 239.2}, 1000)
        self.assertEqual(heater.shown, 240)
        heater.update({"temperature": 238.9}, 2000)
        heater.update({"temperature": 238.9}, 12_500)
        self.assertEqual(heater.shown, 239, "a whole degree away for ten seconds")
        heater.update({"temperature": 230.0}, 13_000)
        self.assertEqual(heater.shown, 230, "a large move is not held back")

    def test_heating_rate_needs_ten_seconds_of_history(self):
        heater = Heater("extruder")
        heater.update({"temperature": 100.0}, 0)
        heater.update({"temperature": 104.0}, 4000)
        self.assertIsNone(heater.rate())
        heater.update({"temperature": 120.0}, 20_000)
        self.assertAlmostEqual(heater.rate(), 1.0)

    def test_pause_and_finish_moments_are_recorded(self):
        printer = samples.printing()
        printer.apply_status({"print_stats": {"state": "paused"}}, 5000, 1234)
        self.assertEqual((printer.job.paused_at, printer.job.paused_at_ms), (1234, 5000))
        printer.apply_status({"print_stats": {"state": "complete"}}, 6000, 4321)
        self.assertEqual(printer.job.finished_at, 4321)

    def test_heaters_and_sensors_are_discovered(self):
        printer = Printer()
        printer.apply_status({
            "heaters": {"available_heaters": ["extruder", "heater_generic chamber"], "available_sensors": ["extruder", "temperature_sensor mcu"]},
            "heater_generic chamber": {"temperature": 45.5, "target": 50},
            "temperature_sensor mcu": {"temperature": 38.0},
        }, 0)
        self.assertEqual(set(printer.thermals.heaters), {"extruder", "heater_generic chamber"})
        self.assertEqual(printer.thermals.sensors, {"temperature_sensor mcu": 38.0})
        self.assertEqual(printer.thermals.chamber(), 45.5)

    def test_light_state_from_a_pin_or_an_led(self):
        pin = Printer("output_pin caselight")
        pin.apply_status({"output_pin caselight": {"value": 0.5}}, 0)
        self.assertTrue(pin.outputs.light)
        led = Printer("led chamber")
        led.apply_status({"led chamber": {"color_data": [[0, 0, 0, 0]]}}, 0)
        self.assertFalse(led.outputs.light)

    def test_events_are_what_must_show_at_once(self):
        printer = samples.printing()
        key = printer.event_key()
        printer.apply_status({"print_stats": {"print_duration": 4000}, "extruder": {"temperature": 241}}, 0)
        self.assertEqual(printer.event_key(), key, "readings wait for the next tick")
        printer.apply_status({"extruder": {"target": 250}}, 0)
        self.assertNotEqual(printer.event_key(), key, "a new target shows at once")


class DeriveTests(unittest.TestCase):
    def test_progress_follows_the_gcode_body(self):
        job = samples.printing().job
        self.assertAlmostEqual(derive.progress(job), 0.47)

    def test_time_left_leans_on_pace_as_the_print_advances(self):
        job = samples.printing().job
        slicer = 8100 - 3780
        pace = 3780 / 0.47 - 3780
        self.assertAlmostEqual(derive.remaining(job), 0.53 * slicer + 0.47 * pace, places=3)

    def test_finish_time_holds_until_it_moves_two_minutes(self):
        hold = derive.FinishHold()
        self.assertEqual(hold.value(1000, "a"), 1000)
        self.assertEqual(hold.value(1090, "a"), 1000)
        self.assertEqual(hold.value(1130, "a"), 1130)
        self.assertEqual(hold.value(5000, "b"), 5000, "a new job starts afresh")

    def test_scenes(self):
        expected = {
            "printing": "printing", "heating": "heating", "paused": "paused", "done": "done",
            "ready": "ready", "error": "error", "offline": "offline", "connecting": "connecting",
            "starting": "starting",
        }
        for name, scene in expected.items():
            self.assertEqual(derive.scene(samples.SCENES[name](), NOW_MS), scene, name)

    def test_a_dropped_link_stays_current_for_thirty_seconds(self):
        printer = samples.printing()
        printer.link.connected = False
        printer.link.last_message_ms = NOW_MS - 29_000
        self.assertEqual(derive.scene(printer, NOW_MS), "printing")
        self.assertEqual(derive.scene(printer, NOW_MS + 2000), "offline")

    def test_job_titles(self):
        self.assertEqual(derive.job_title("parts/Cable clip x8 PETG.gcode"), "Cable clip x8 PETG")


# Canvas and fonts --------------------------------------------------------


class CanvasTests(unittest.TestCase):
    def test_panel_image_matches_per_pixel_rotation_in_both_mountings(self):
        generator = random.Random(7)
        for rotation in (0, 180):
            canvas = Canvas(rotation)
            black = {(generator.randrange(296), generator.randrange(128)) for _ in range(3000)}
            for x, y in black:
                canvas.set_pixel(x, y, BLACK)
            reference = pico_fakes.FakeFrameBuffer(bytearray([0xFF] * (296 * 128 // 8)), 128, 296, pico_fakes.MONO_HLSB)
            for x, y in black:
                reference.pixel(*((y, 295 - x) if rotation == 0 else (127 - y, x)), 0)
            self.assertEqual(bytes(canvas.to_panel()), bytes(reference.buffer), rotation)

    def test_glyphs_are_drawn_from_the_font_bitmaps(self):
        canvas = Canvas()
        canvas.text("700_36", 10, 50, "8")
        glyph, width, height, offset_x, offset_y = font("700_36").glyph("8")
        top = 50 - offset_y - height
        for y in range(height):
            for x in range(width):
                expected = BLACK if glyph.pixel(x, y) else WHITE
                self.assertEqual(canvas.pixel(10 + offset_x + x, top + y), expected)

    def test_white_text_on_black_leaves_the_background(self):
        canvas = Canvas()
        canvas.clear(BLACK)
        canvas.text("700_14", 5, 20, "Hi", WHITE)
        colors = {canvas.pixel(x, y) for x in range(5, 25) for y in range(8, 22)}
        self.assertEqual(colors, {BLACK, WHITE})
        self.assertEqual(canvas.pixel(100, 100), BLACK)

    def test_long_text_is_cut_with_an_ellipsis(self):
        self.assertEqual(font(STOCK).fit("Cable clip x8 PETG", 100), "Cable clip…")
        self.assertEqual(font("700_14").fit("Cable clip x8 PETG", 100), "Cable clip…")
        self.assertEqual(font(STOCK).fit("short", 100), "short")

    def test_small_text_is_the_built_in_font_on_its_baseline(self):
        canvas = Canvas()
        canvas.text(STOCK, 10, 30, "H")
        reference = pico_fakes.FakeFrameBuffer(bytearray(8), 8, 8, pico_fakes.MONO_VLSB)
        reference.text("H", 0, 0, 1)
        for y in range(8):
            for x in range(8):
                expected = BLACK if reference.pixel(x, y) else WHITE
                self.assertEqual(canvas.pixel(10 + x, 23 + y), expected, (x, y))

    def test_the_built_in_font_gains_degree_and_middle_dot(self):
        canvas = Canvas()
        canvas.text(STOCK, 0, 10, "°·")
        self.assertEqual(canvas.pixel(2, 3), BLACK)  # ring of the degree sign
        self.assertEqual(canvas.pixel(2, 4), WHITE)  # its hollow centre
        self.assertEqual(canvas.pixel(11, 6), BLACK)  # the dot

    def test_characters_outside_the_fonts(self):
        self.assertEqual(printable("Kabelklips ÆØÅ"), "Kabelklips AEOA")
        self.assertEqual(printable("240°"), "240°")
        self.assertEqual(printable("→"), "?")

    def test_rounded_shapes_are_symmetric(self):
        canvas = Canvas()
        canvas.round_fill(10, 10, 40, 20, 5)
        for y in range(10, 30):
            row = [canvas.pixel(x, y) for x in range(10, 50)]
            self.assertEqual(row, row[::-1])
        self.assertEqual(canvas.pixel(10, 10), WHITE)
        self.assertEqual(canvas.pixel(30, 20), BLACK)

    def test_invert_swaps_colours_inside_rounded_corners(self):
        canvas = Canvas()
        canvas.round_rect(10, 3, 40, 20, 5, thickness=2)
        before = bytes(canvas.buffer)
        canvas.invert(10, 3, 40, 20, 5)
        self.assertEqual(canvas.pixel(10, 3), WHITE, "outside the corner stays white")
        self.assertEqual(canvas.pixel(30, 13), BLACK, "the inside turns black")
        self.assertEqual(canvas.pixel(30, 3), WHITE, "the border turns white")
        for y in range(3, 23):
            row = [canvas.pixel(x, y) for x in range(10, 50)]
            self.assertEqual(row, row[::-1])
        canvas.invert(10, 3, 40, 20, 5)
        self.assertEqual(bytes(canvas.buffer), before, "inverting twice restores the image")

    def test_wrap(self):
        self.assertEqual(wrap("one two three four", 9, 2), ["one two", "three…"])
        self.assertEqual(wrap("short", 9, 2), ["short"])


# Screens -----------------------------------------------------------------


def glance(printer, clock=None):
    canvas = RecordingCanvas()
    ui = GlanceUi(canvas, samples.Settings(), clock or samples.FixedClock())
    scene = ui.render(printer, NOW_MS)
    return canvas, ui, scene


class GlanceTests(unittest.TestCase):
    def test_printing_leads_with_the_finish_time(self):
        canvas, _, scene = glance(samples.printing())
        self.assertEqual(scene, ("printing", False))
        self.assertEqual(canvas.texts[:4], ["PRINTING", "Cable clip x8 PETG", "DONE AT", "14:05"])
        self.assertIn("47%", canvas.texts)
        self.assertIn("1h 12m left", canvas.texts)

    def test_without_a_clock_the_hero_is_time_left(self):
        canvas, _, _ = glance(samples.printing(), samples.FixedClock(synced=False))
        self.assertIn("TIME LEFT", canvas.texts)
        self.assertIn("1h 12m", canvas.texts)

    def test_a_finish_on_another_day_shows_the_weekday(self):
        printer = samples.printing()
        printer.job.estimated_time = 3780 + 86_400
        printer.job.file_position = 100_000
        canvas, _, _ = glance(printer)
        self.assertTrue(any(text.startswith(("Thu ", "Fri ")) for text in canvas.texts), canvas.texts)

    def test_done_tells_when_the_part_can_come_off(self):
        canvas, _, _ = glance(samples.done())
        self.assertIn("remove part below 35°", canvas.texts)
        canvas, _, _ = glance(samples.SCENES["done-cool"]())
        self.assertIn("Bed 34° · ready to remove", canvas.texts)
        self.assertIn("Finished 14:05 · 2h 18m · 41 g PETG", canvas.texts)

    def test_error_inverts_and_offline_counts_as_alert(self):
        canvas, _, scene = glance(samples.error())
        self.assertEqual(scene, ("error", True))
        self.assertEqual(canvas.pixel(150, 120), BLACK)
        self.assertIn("MCU 'mcu' shutdown: Timer too close", canvas.texts)
        _, _, scene = glance(samples.offline())
        self.assertEqual(scene, ("offline", True))

    def test_offline_says_when_it_last_heard(self):
        canvas, _, _ = glance(samples.offline())
        self.assertIn("Last heard from 12:02 · retrying", canvas.texts)
        canvas, _, _ = glance(samples.offline(), samples.FixedClock(synced=False))
        self.assertIn("Last heard 51 min ago · retrying", canvas.texts)

    def test_a_swipe_opens_details_which_close_by_themselves(self):
        canvas, ui, _ = glance(samples.printing())
        printer = samples.printing()
        self.assertTrue(ui.handle_gesture((SWIPE, 1), printer, NOW_MS))
        self.assertEqual(ui.render(printer, NOW_MS)[0], DETAILS)
        self.assertIn("4.1 / 10.2 m", canvas.texts)
        self.assertEqual(ui.render(printer, NOW_MS + 61_000)[0], "printing")

    def test_details_are_not_offered_on_alerts(self):
        _, ui, _ = glance(samples.error())
        self.assertFalse(ui.handle_gesture((SWIPE, 1), samples.error(), NOW_MS))
        self.assertFalse(ui.handle_gesture((TAP, (10, 10)), samples.printing(), NOW_MS))


class ConsoleTests(unittest.TestCase):
    def setUp(self):
        self.canvas = RecordingCanvas()
        self.actions = []
        self.ui = ConsoleUi(self.canvas, samples.Settings(), samples.FixedClock(), lambda command, description: self.actions.append((description, command)))

    def render(self, printer):
        return self.ui.render(printer, NOW_MS)

    def tap(self, printer, x, y):
        return self.ui.handle_gesture((TAP, (x, y)), printer, NOW_MS)

    def test_pause_runs_at_once(self):
        printer = samples.printing()
        self.render(printer)
        self.assertTrue(self.tap(printer, 100, 110))
        self.assertEqual(self.actions[0][0], "Pause")

    def test_the_pressed_control_is_reported_once(self):
        printer = samples.printing()
        self.render(printer)
        self.tap(printer, 100, 110)
        self.assertEqual(self.ui.take_pressed(), (42, 94, 120, 30, 5), "the Pause button")
        self.assertIsNone(self.ui.take_pressed())
        self.tap(printer, 10, 42)
        self.assertIsNone(self.ui.take_pressed(), "a rail tab opens its page without a press")
        self.tap(printer, 200, 40)
        self.assertIsNone(self.ui.take_pressed(), "a tap beside the controls presses nothing")

    def test_cancel_asks_first_and_the_key_confirms(self):
        printer = samples.printing()
        self.render(printer)
        self.tap(printer, 250, 110)
        self.assertEqual(self.actions, [])
        self.assertEqual(self.render(printer), ("confirm", False))
        self.assertIn("47% done · 1h 03m in · 16 g used", self.canvas.texts)
        self.assertTrue(self.ui.handle_key(CONFIRM, printer, NOW_MS))
        self.assertEqual(self.actions[0][0], "Cancel")
        self.assertIsNone(self.ui.confirm)

    def test_keep_printing_dismisses(self):
        printer = samples.printing()
        self.render(printer)
        self.tap(printer, 250, 110)
        self.render(printer)
        self.tap(printer, 40, 100)
        self.assertIsNone(self.ui.confirm)
        self.assertEqual(self.actions, [])

    def test_rail_swipes_and_keys_change_pages(self):
        printer = samples.ready()
        self.render(printer)
        self.tap(printer, 10, 70)
        self.assertEqual(self.ui.page, JOBS)
        self.ui.handle_gesture((SWIPE, 1), printer, NOW_MS)
        self.assertEqual(self.ui.page, MACHINE)
        self.ui.handle_key(NEXT, printer, NOW_MS)
        self.assertEqual(self.ui.page, NOW)
        self.ui.handle_key(PREVIOUS, printer, NOW_MS)
        self.assertEqual(self.ui.page, MACHINE)

    def test_presets_set_both_heaters_and_the_matching_one_is_filled(self):
        printer = samples.heating()
        self.ui.page = HEAT
        self.render(printer)
        self.tap(printer, 70, 100)  # PLA
        self.assertEqual(self.actions[0][0], "Set PLA")
        sent = []
        run(self.actions[0][1](types.SimpleNamespace(gcode=lambda script: _record(sent, script))))
        self.assertEqual(sent, ["SET_HEATER_TEMPERATURE HEATER=extruder TARGET=200\nSET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=60"])
        self.actions.clear()
        self.tap(printer, 150, 100)  # PETG is already set
        self.assertEqual(self.actions, [])

    def test_jobs_scroll_and_reprint_asks(self):
        printer = samples.ready()
        self.ui.page = JOBS
        self.render(printer)
        self.assertTrue(self.ui.handle_gesture((SCROLL, 1), printer, NOW_MS))
        self.render(printer)
        self.assertIn("Bracket", self.canvas.texts)
        self.tap(printer, 120, 30)
        self.assertEqual(self.ui.confirm.title, "Print this again?")

    def test_motion_is_disabled_while_printing(self):
        printer = samples.printing()
        self.ui.page = MACHINE
        self.render(printer)
        self.tap(printer, 220, 20)  # Motors
        self.tap(printer, 70, 80)  # Home
        self.assertEqual(self.actions, [])
        self.tap(printer, 70, 20)  # Light
        self.assertEqual(self.actions[0][0], "Light")

    def test_a_failure_is_shown_and_expires(self):
        printer = samples.printing()
        self.ui.notify("Pause failed: Klippy busy", NOW_MS)
        self.render(printer)
        self.assertIn("Pause failed: Klippy busy", self.canvas.texts)
        self.ui.render(printer, NOW_MS + 11_000)
        self.assertNotIn("Pause failed: Klippy busy", self.canvas.texts)


async def _record(sent, script):
    sent.append(script)


# Inputs ------------------------------------------------------------------


class TouchTests(unittest.TestCase):
    def test_controller_coordinates_map_to_canvas_in_both_mountings(self):
        self.assertEqual(to_canvas(0, 127, 0), (295, 0))
        self.assertEqual(to_canvas(0, 127, 180), (0, 127))
        self.assertIsNone(to_canvas(296, 0, 0))

    def gesture(self, *points):
        gesture = Gesture()
        for point in points:
            gesture.add(point)
        return gesture.classify()

    def test_gestures(self):
        self.assertEqual(self.gesture((100, 10), (108, 18)), (TAP, (100, 10)))
        self.assertEqual(self.gesture((250, 60), (150, 64)), (SWIPE, 1))
        self.assertEqual(self.gesture((40, 60), (120, 50)), (SWIPE, -1))
        self.assertEqual(self.gesture((150, 110), (152, 40)), (SCROLL, 1))
        self.assertIsNone(self.gesture((100, 20), (150, 60)))
        self.assertIsNone(self.gesture())

    def controller(self, interrupt_level=1):
        controller = TouchController()
        controller._interrupt(interrupt_level)
        return controller

    def test_a_report_raised_before_start_up_is_released(self):
        controller = self.controller()
        controller.initialize()
        self.assertIsNotNone(getattr(controller._interrupt, "handler", None))
        self.assertEqual(controller._i2c.writes[-1], (0x1001, b"\x00"))

    def test_a_missed_edge_does_not_silence_touch(self):
        controller = self.controller(interrupt_level=0)

        async def scenario():
            return await asyncio.wait_for(controller.wait_for_report(), 1)

        self.assertTrue(run(scenario()), "INT held low is a pending report")

    def test_an_edge_or_a_timeout_ends_the_wait(self):
        controller = self.controller()

        async def scenario():
            self.assertFalse(await controller.wait_for_report(30))
            asyncio.get_running_loop().call_later(0.01, controller._report.set)
            self.assertTrue(await controller.wait_for_report(500))

        run(scenario())

    def test_a_slow_controller_is_waited_for(self):
        controller = self.controller()
        scans = iter([[]] * 5 + [[0x48]])
        controller._i2c.scan = lambda: next(scans)
        controller.initialize()
        self.assertEqual(controller._reset.history.count(0), 1, "answered within the wait, no second reset")

    def scripted_buses(self, controller, answers):
        buses = []

        def open_bus():
            bus = pico_fakes.FakeI2c()
            bus.scan = lambda: [0x48] if next(answers, False) else []
            buses.append(bus)
            return bus

        controller._open_bus = open_bus
        controller._i2c = open_bus()
        return buses

    def test_a_silent_controller_gets_a_freed_bus_and_another_reset(self):
        from alabaster_screen import touch as touch_module

        polls = touch_module.STARTUP_MS // touch_module.STARTUP_POLL_MS
        controller = self.controller()
        buses = self.scripted_buses(controller, iter([False] * polls + [True]))
        controller.initialize()
        self.assertEqual(controller._reset.history.count(0), 2)
        self.assertEqual(len(buses), 2, "the bus is opened afresh after being freed")
        self.assertEqual(controller._interrupt.pull, pico_fakes.FakePin.PULL_UP, "INT is pulled up once the controller runs")

        controller = self.controller()
        buses = self.scripted_buses(controller, iter(()))
        with self.assertRaises(OSError):
            controller.initialize()
        self.assertEqual(len(buses), 1 + touch_module.INITIALIZE_ATTEMPTS)


# Panel driver ------------------------------------------------------------


class EpaperDisplayTests(unittest.TestCase):
    def make_display(self):
        display = EpaperDisplay()
        display.data_writes = []
        write = display._spi.write

        def recording(data):
            display.data_writes.append(display._dc() == 1)
            write(data)

        display._spi.write = recording
        return display

    def commands(self, display):
        writes = display._spi.writes
        pairs = []
        index = 0
        while index < len(writes):
            command, data = writes[index][0], b""
            if index + 1 < len(writes) and display.data_writes[index + 1]:
                data = writes[index + 1]
                index += 1
            pairs.append((command, data))
            index += 1
        return pairs

    def cleared(self, display):
        """Whether the last show cleared the panel: three partial updates, never the full one."""
        updates = [data for command, data in self.commands(display) if command == 0x22 and data in (b"\x0f", b"\xf7")]
        return updates == [b"\x0f"] * 3

    def test_partial_refresh_uses_the_shown_frame_as_reference(self):
        display = self.make_display()
        first = bytes(range(256)) * 18 + bytes(128)
        second = bytes(reversed(first))
        run(display.show(first, partial=True))
        self.assertTrue(self.cleared(display), "the first frame is always cleared")
        display._spi.writes.clear()
        display.data_writes.clear()
        run(display.show(second, partial=True))
        partial = self.commands(display)
        self.assertIn((0x32, _PARTIAL_WAVEFORM), partial)
        self.assertLess(partial.index((0x26, first)), partial.index((0x24, second)))
        display.invalidate()
        display._spi.writes.clear()
        display.data_writes.clear()
        run(display.show(first, partial=True))
        self.assertTrue(self.cleared(display))
        display._spi.writes.clear()
        display.data_writes.clear()
        run(display.show(first, partial=False))
        self.assertTrue(self.cleared(display), "a refresh that is not in place clears instead of flashing")

    def test_clearing_drives_every_pixel_black_then_white_without_a_full_refresh(self):
        display = self.make_display()
        frame = bytes(range(256)) * 18 + bytes(128)
        black, white = bytes(4736), b"\xff" * 4736
        run(display.show_cleared(frame))
        commands = self.commands(display)
        self.assertTrue(self.cleared(display))
        writes = [command for command in commands if command[0] in (0x24, 0x26)]
        self.assertEqual(writes, [(0x26, white), (0x24, black), (0x26, black), (0x24, white), (0x26, white), (0x24, frame)])
        display._spi.writes.clear()
        display.data_writes.clear()
        run(display.show(bytes(reversed(frame)), partial=True))
        self.assertIn((0x26, frame), self.commands(display), "the next partial refresh starts from the frame")

    def test_grey_refresh_clears_quietly_then_sets_the_greys_without_blinking(self):
        display = self.make_display()
        new, old = bytes(range(256)) * 18 + bytes(128), bytes((0x5A,)) * 4736
        run(display.show_gray(new, old))
        commands = self.commands(display)
        updates = [data for command, data in commands if command == 0x22 and data in (b"\x0f", b"\xf7", b"\xc7")]
        self.assertEqual(updates, [b"\x0f", b"\x0f", b"\xc7"], "black, white, then the greys; never the full refresh")
        self.assertEqual(len(_GRAY_WAVEFORM), 159)
        self.assertEqual(_GRAY_WAVEFORM[67:74], bytes(7), "Waveshare's black-then-white group is left to the clearing")
        self.assertEqual(_GRAY_WAVEFORM[74:81], bytes((0x00, 0x02, 0x00, 0x05, 0x14, 0x00, 0x00)), "the grey steps stay")
        self.assertIn((0x32, _GRAY_WAVEFORM[:153]), commands)
        self.assertIn((0x04, bytes((0x41, 0xAE, 0x32))), commands)
        self.assertIn((0x2C, bytes((0x28,))), commands)
        self.assertLess(commands.index((0x24, new)), commands.index((0x26, old)))
        self.assertEqual(commands[-2:], [(0x22, bytes((0xC7,))), (0x20, b"")])
        display._spi.writes.clear()
        display.data_writes.clear()
        run(display.show(new, partial=True))
        self.assertTrue(self.cleared(display), "the grey image is no base for a partial refresh")

    def test_waveform_strengthens_waveshares_table(self):
        self.assertEqual(partial_waveform(10, 1, 1), WAVESHARE_PARTIAL_LUT)
        differences = [i for i in range(153) if _PARTIAL_WAVEFORM[i] != WAVESHARE_PARTIAL_LUT[i]]
        self.assertEqual(differences, [66, 67])


# Settings ----------------------------------------------------------------


class SettingsTests(unittest.TestCase):
    def config(self, **values):
        source = types.SimpleNamespace(WIFI_SSID="wifi", WIFI_PASSWORD="secret", MOONRAKER_HOST="voron.local", MOONRAKER_PORT=7125)
        for name, value in values.items():
            setattr(source, name, value)
        return source

    def test_defaults(self):
        settings = Settings(self.config())
        self.assertEqual((settings.role, settings.rotation, settings.release_temperature), ("glance", 0, 35))
        self.assertEqual(settings.timezone, "CET-1CEST,M3.5.0,M10.5.0/3")
        self.assertEqual(len(settings.presets), 3)
        self.assertEqual(settings.idle_image, "space")
        self.assertEqual(Settings(self.config(IDLE_IMAGE="voron")).idle_image, "voron")

    def test_invalid_values_are_refused(self):
        for values in (
            {"ROLE": "kiosk"}, {"ROTATION": 90}, {"MOONRAKER_PORT": 0}, {"TIMEZONE": "Oslo"},
            {"LIGHT": "caselight"}, {"PRESETS": ()}, {"IDLE_IMAGE": "cats"},
        ):
            with self.assertRaises(ValueError, msg=values):
                Settings(self.config(**values))


# WebSocket ---------------------------------------------------------------


class RecordingWriter:
    def __init__(self):
        self.data = bytearray()

    def write(self, data):
        self.data.extend(data)

    async def drain(self):
        pass

    def close(self):
        pass

    async def wait_closed(self):
        pass


class WebSocketTests(unittest.TestCase):
    def test_frames_are_masked_and_sized(self):
        frame = encode_frame(0x1, b"hello", b"\x01\x02\x03\x04")
        self.assertEqual(frame[:2], b"\x81\x85")
        self.assertEqual(bytes(frame[6 + i] ^ frame[2 + (i & 3)] for i in range(5)), b"hello")
        self.assertEqual(encode_frame(0x1, bytes(300), b"\0\0\0\0")[:4], b"\x81\xfe\x01\x2c")

    def test_fragmented_text_survives_an_interleaved_ping(self):
        async def scenario():
            reader = asyncio.StreamReader()
            reader.feed_data(b"\x01\x03hel" + b"\x89\x00" + b"\x80\x02lo")
            writer = RecordingWriter()
            return await WebSocket(reader, writer).receive_text(), writer.data

        text, sent = run(scenario())
        self.assertEqual((text, sent[0]), ("hello", 0x8A))

    def test_end_of_stream_and_oversize(self):
        async def ended():
            reader = asyncio.StreamReader()
            reader.feed_data(b"\x81\x05he")
            reader.feed_eof()
            await WebSocket(reader, RecordingWriter()).receive_text()

        async def oversized():
            reader = asyncio.StreamReader()
            reader.feed_data(b"\x81\x7e\x01\x00")
            await WebSocket(reader, RecordingWriter(), max_message_bytes=100).receive_text()

        with self.assertRaises(WebSocketClosed):
            run(ended())
        with self.assertRaisesRegex(OSError, "larger than"):
            run(oversized())

    def test_handshake_checks_the_accept_key(self):
        async def scenario(correct):
            writer = RecordingWriter()
            reader = asyncio.StreamReader()
            original = writer.write

            def respond(data):
                original(data)
                key = next(line.split(b": ")[1] for line in bytes(data).split(b"\r\n") if line.startswith(b"Sec-WebSocket-Key"))
                accept = base64.b64encode(hashlib.sha1(key + b"258EAFA5-E914-47DA-95CA-C5AB0DC85B11").digest())
                reader.feed_data(b"HTTP/1.1 101 Switching Protocols\r\nSec-WebSocket-Accept: " + (accept if correct else b"x") + b"\r\n\r\n")

            writer.write = respond
            await _handshake(reader, writer, "voron.local", 7125, "/websocket", "key123")
            return bytes(writer.data)

        self.assertIn(b"X-Api-Key: key123\r\n", run(scenario(True)))
        with self.assertRaisesRegex(OSError, "Accept"):
            run(scenario(False))


# Moonraker session ---------------------------------------------------------


class ScriptedSocket:
    """Answers each JSON-RPC method from a script; an unscripted method never answers."""

    def __init__(self, script=None):
        self.script = script or {}
        self.closed = False
        self.methods = []
        self.params = []
        self.incoming = asyncio.Queue()

    async def send_text(self, text):
        message = json.loads(text)
        method = message["method"]
        self.methods.append(method)
        self.params.append(message.get("params"))
        if method not in self.script:
            return
        reply = self.script[method]
        if callable(reply):
            reply = reply()
        response = {"jsonrpc": "2.0", "id": message["id"]}
        if isinstance(reply, RpcError):
            response["error"] = {"code": reply.code, "message": str(reply)}
        else:
            response["result"] = reply
        self.incoming.put_nowait(json.dumps(response))

    def notify(self, method, *params):
        self.incoming.put_nowait(json.dumps({"jsonrpc": "2.0", "method": method, "params": list(params)}))

    def drop(self):
        self.incoming.put_nowait(WebSocketClosed("connection ended"))

    async def receive_text(self):
        item = await self.incoming.get()
        if isinstance(item, BaseException):
            raise item
        return item

    async def close(self):
        self.closed = True


def ready_script(**overrides):
    script = {
        "server.connection.identify": {"connection_id": 1},
        "server.info": {"klippy_state": "ready", "moonraker_version": "v0.9.3", "components": ["spoolman"]},
        "printer.objects.query": {"status": {"heaters": {"available_heaters": ["extruder", "heater_bed"], "available_sensors": ["temperature_sensor chamber"]}}},
        "printer.objects.subscribe": {"status": {
            "print_stats": {"state": "standby", "filename": ""},
            "extruder": {"temperature": 24.2, "target": 0},
            "heaters": {"available_heaters": ["extruder", "heater_bed"], "available_sensors": []},
            "webhooks": {"state": "ready", "state_message": "Printer is ready"},
        }},
        "printer.info": {"hostname": "voron", "software_version": "v0.13.0", "state_message": "Printer is ready"},
        "server.history.list": {"jobs": [{"filename": "a.gcode", "status": "completed", "end_time": 1, "total_duration": 60}]},
        "server.job_queue.status": {"queued_jobs": [{"filename": "b.gcode"}], "queue_state": "ready"},
        "server.spoolman.get_spool_id": {"spool_id": 7},
        "server.spoolman.proxy": {"response": {"filament": {"name": "Galaxy Black", "material": "PETG"}, "remaining_weight": 612}, "error": None},
    }
    script.update(overrides)
    return script


class SessionTests(unittest.TestCase):
    PATCHED = ("WebSocket", "SUPERVISE_INTERVAL_S", "SILENCE_LIMIT_MS", "STARTUP_POLL_MS")

    def setUp(self):
        self.saved = {name: getattr(moonraker, name) for name in self.PATCHED}
        moonraker.SUPERVISE_INTERVAL_S = 0.005
        self.changes = 0

    def tearDown(self):
        for name, value in self.saved.items():
            setattr(moonraker, name, value)

    def session(self, socket, printer, sample_host=False):
        async def connect(*_args, **_kwargs):
            return socket

        moonraker.WebSocket = types.SimpleNamespace(connect=connect)

        def changed():
            self.changes += 1

        return MoonrakerSession("host", 7125, "", printer, samples.FixedClock(), changed, sample_host)

    def run_until(self, socket, session, condition):
        async def scenario():
            running = asyncio.create_task(session.run())
            for _ in range(200):
                await asyncio.sleep(0.005)
                if condition():
                    break
            socket.drop()
            with self.assertRaises(Exception):
                await asyncio.wait_for(running, 1)

        run(scenario())

    def test_a_ready_printer_fills_every_domain(self):
        socket = ScriptedSocket(ready_script())
        printer = Printer()
        session = self.session(socket, printer)
        self.run_until(socket, session, lambda: printer.material.material == "PETG")
        self.assertTrue(session.identified)
        self.assertFalse(printer.link.connected)
        self.assertEqual(printer.thermals.heater("extruder").actual, 24.2)
        self.assertEqual(printer.link.hostname, "voron")
        self.assertEqual(printer.history.last()["filename"], "a.gcode")
        self.assertEqual(printer.queue.files, ["b.gcode"])
        self.assertEqual(printer.material.remaining_g, 612)
        subscribed = socket.params[socket.methods.index("printer.objects.subscribe")]["objects"]
        self.assertEqual(subscribed["extruder"], ["temperature", "target", "power"])
        self.assertEqual(subscribed["temperature_sensor chamber"], ["temperature"])
        self.assertTrue(socket.closed)

    def test_host_figures_are_sampled_only_for_the_console(self):
        for sample_host, expected in ((False, None), (True, 52.0)):
            socket = ScriptedSocket(ready_script())
            printer = Printer()
            session = self.session(socket, printer, sample_host)
            sent = []

            def condition():
                if printer.link.hostname and not sent:
                    sent.append(1)
                    socket.notify("notify_proc_stat_update", {"cpu_temp": 52.0, "system_cpu_usage": {"cpu": 12.5}})
                    socket.notify("notify_status_update", {"fan": {"speed": 0.5}}, 1.0)
                return printer.outputs.fan_speed == 0.5

            self.run_until(socket, session, condition)
            self.assertEqual(printer.host.cpu_temperature, expected)

    def test_a_silent_link_is_dead(self):
        moonraker.SILENCE_LIMIT_MS = 30
        socket = ScriptedSocket(ready_script())
        session = self.session(socket, Printer())

        async def scenario():
            with self.assertRaisesRegex(OSError, "stopped responding"):
                await asyncio.wait_for(session.run(), 1)

        run(scenario())

    def test_klipper_starting_into_an_error_is_noticed_by_polling(self):
        moonraker.STARTUP_POLL_MS = 10
        states = iter(("startup", "startup", "error"))
        socket = ScriptedSocket(ready_script(**{
            "server.info": lambda: {"klippy_state": next(states, "error")},
            "printer.info": {"state": "error", "state_message": "Option 'x' is not valid"},
        }))
        printer = Printer()
        self.run_until(socket, self.session(socket, printer), lambda: printer.link.klippy == "error")
        self.assertEqual(printer.link.klippy_message, "Option 'x' is not valid")

    def test_failed_metadata_is_not_requested_on_every_update(self):
        script = ready_script(**{"server.files.metadata": RpcError(404, "Metadata not available")})
        script["printer.objects.subscribe"]["status"]["print_stats"] = {"state": "printing", "filename": "part.gcode"}
        socket = ScriptedSocket(script)
        printer = Printer()
        sent = []

        def condition():
            if printer.job.state == "printing" and len(sent) < 10:
                sent.append(1)
                socket.notify("notify_status_update", {"virtual_sdcard": {"file_position": len(sent)}}, 0)
            return len(sent) >= 10

        self.run_until(socket, self.session(socket, printer), condition)
        self.assertEqual(socket.methods.count("server.files.metadata"), 1)

    def test_commands_reach_moonraker(self):
        socket = ScriptedSocket(ready_script(**{"printer.gcode.script": "ok", "printer.print.pause": "ok"}))
        printer = Printer()
        session = self.session(socket, printer)
        done = []

        async def scenario():
            running = asyncio.create_task(session.run())
            for _ in range(100):
                await asyncio.sleep(0.005)
                if session.ready and printer.link.hostname:
                    break
            await session.gcode("M84")
            await session.pause()
            done.append(True)
            socket.drop()
            with self.assertRaises(Exception):
                await asyncio.wait_for(running, 1)

        run(scenario())
        self.assertEqual(done, [True])
        self.assertIn({"script": "M84"}, socket.params)
        self.assertIn("printer.print.pause", socket.methods)


# Boot screen -------------------------------------------------------------


class BootTests(unittest.TestCase):
    def test_every_idle_image_is_generated_current_and_selectable(self):
        sources = gen_pico_idle.sources()
        self.assertEqual(sorted(sources), sorted(IDLE_IMAGES))
        for name, source in sources.items():
            planes = idle.planes(name)
            self.assertEqual(planes[0] + planes[1], gen_pico_idle.build(source), name)
        logo = gen_pico_idle.levels(gen_pico_idle.read_png(sources["voron"]))
        self.assertEqual(
            {level for row in logo for level in row}, {0, 1, 2, 3},
            "artwork drawn in the four greys comes through without dithering",
        )

    def test_idle_levels_map_to_the_grey_waveforms_planes(self):
        image = [[0] * 296 for _ in range(128)]
        image[0][:4] = [gen_pico_idle.WHITE, gen_pico_idle.LIGHT, gen_pico_idle.DARK, gen_pico_idle.BLACK]
        new, old = gen_pico_idle.planes(image)
        self.assertEqual([new[x] & 1 for x in range(4)], [0, 1, 0, 1])
        self.assertEqual([old[x] & 1 for x in range(4)], [0, 0, 1, 1])
        self.assertEqual(
            gen_pico_idle.levels([[(255, 255, 255), (170, 170, 170), (85, 85, 85), (0, 0, 0)] + [(255, 255, 255)] * 292] * 128)[0][:4],
            [0, 1, 2, 3],
        )

    def test_the_splash_module_is_current(self):
        source = (pico_fakes.TARGET / "alabaster_screen" / "splash.py").read_text(encoding="utf-8")
        self.assertEqual(source, gen_pico_splash.build())

    def test_draws_the_mark_the_name_and_the_status(self):
        canvas = RecordingCanvas()
        BootScreen(canvas).draw(boot_module.JOINING_WIFI)
        self.assertEqual(canvas.texts, ["SCREEN", "v0.1.0", "Joining Wi-Fi"])
        apex = [y for y in range(16, 112) if canvas.pixel(58, y) == BLACK]
        self.assertEqual(apex[0], 16 + 7, "the apex's top edge, 5 of 64 units down")
        name = [x for x in range(112, 296) if any(canvas.pixel(x, y) == BLACK for y in range(40, 63))]
        self.assertEqual(name[0], 118)
        self.assertLess(name[-1], 288)

    def test_status_follows_the_connection(self):
        screen = BootScreen(Canvas())
        printer = Printer()
        self.assertEqual(screen.status(printer), boot_module.JOINING_WIFI)
        self.assertEqual(BootScreen(Canvas(), restarted=True).status(printer), boot_module.RESTARTED)
        printer.link.device_address = "192.168.1.57"
        self.assertEqual(screen.status(printer), boot_module.FINDING_PRINTER)
        printer.link.connected = True
        self.assertEqual(screen.status(printer), boot_module.WAITING_FOR_KLIPPER)

    def test_holds_three_seconds_then_until_the_state_arrives(self):
        screen = BootScreen(Canvas())
        self.assertFalse(screen.finished(samples.ready(), False, NOW_MS), "not before it was shown")
        screen.shown_ms = NOW_MS
        self.assertFalse(screen.finished(samples.ready(), False, NOW_MS + 2_999))
        self.assertTrue(screen.finished(samples.ready(), False, NOW_MS + 3_000))
        self.assertFalse(screen.finished(samples.connecting(), False, NOW_MS + 3_000), "still connecting")
        self.assertTrue(screen.finished(samples.connecting(), True, NOW_MS + 3_000), "the Connecting screen explains a failure")
        self.assertTrue(screen.finished(samples.error(), False, NOW_MS + 3_000))
        self.assertFalse(screen.finished(samples.starting(), False, NOW_MS + 29_999))
        self.assertTrue(screen.finished(samples.starting(), False, NOW_MS + 30_000))
        subscribing = samples.connecting()
        subscribing.link.connected = subscribing.link.ever_connected = True
        subscribing.link.klippy = "ready"
        self.assertFalse(screen.finished(subscribing, False, NOW_MS + 3_000), "the state has not arrived yet")


# App ---------------------------------------------------------------------


class FakeDisplay:
    def __init__(self):
        self.shown = []

    async def show(self, frame, partial=False):
        self.shown.append((bytes(frame), partial))

    async def show_gray(self, ram_new, ram_old):
        self.shown.append((b"grey", "grey"))

    def invalidate(self):
        pass


class FakeWlan:
    def isconnected(self):
        return True

    def ifconfig(self):
        return ("192.168.1.57", "255.255.255.0", "192.168.1.1", "192.168.1.1")

    def status(self, name=None):
        return -61 if name == "rssi" else 3


class AppTests(unittest.TestCase):
    def make_app(self, printer, ui_class=GlanceUi, interval_ms=50, boot=False):
        canvas = Canvas()
        settings = samples.Settings()
        settings.moonraker_host, settings.moonraker_port, settings.moonraker_api_key = "voron.local", 7125, ""
        if ui_class is GlanceUi:
            ui = GlanceUi(canvas, settings, samples.FixedClock())
        else:
            ui = ConsoleUi(canvas, settings, samples.FixedClock(), lambda *args: None)
        ui.reading_interval_ms = lambda interacting: interval_ms
        display = FakeDisplay()
        app = AlabasterScreen(
            settings, printer, samples.FixedClock(), canvas, ui, display, None, None, FakeWlan(),
            boot=BootScreen(canvas) if boot else None,
        )
        return app, display

    def live(self, printer):
        printer.link.last_message_ms = time.ticks_ms()
        return printer

    def test_events_refresh_at_once_and_readings_on_the_tick(self):
        printer = self.live(samples.ready())
        app, display = self.make_app(printer, interval_ms=150)

        async def scenario():
            loop = asyncio.create_task(app._display_loop())
            await asyncio.sleep(0.02)
            self.assertEqual([partial for _, partial in display.shown], [False], "the first frame is full")
            printer.apply_status({"extruder": {"target": 240}}, time.ticks_ms())
            app.data_changed()
            await asyncio.sleep(0.02)
            self.assertEqual(len(display.shown), 2, "a new target shows at once")
            self.assertTrue(display.shown[1][1], "in place, with a partial refresh")
            printer.thermals.heater("extruder").shown = 99
            app.data_changed()
            await asyncio.sleep(0.03)
            self.assertEqual(len(display.shown), 2, "a reading waits for the tick")
            await asyncio.sleep(0.2)
            self.assertEqual(len(display.shown), 3)
            loop.cancel()

        run(scenario())

    def test_console_shows_a_shutdown_and_the_restart_in_place(self):
        printer = self.live(samples.printing())
        app, display = self.make_app(printer, ui_class=ConsoleUi)

        async def scenario():
            loop = asyncio.create_task(app._display_loop())
            await asyncio.sleep(0.02)
            printer.apply_status({"webhooks": {"state": "shutdown", "state_message": "Shutdown due to M112 command"}}, time.ticks_ms())
            app.data_changed()
            await asyncio.sleep(0.02)
            self.assertEqual(app._shown_key, "page0-error")
            printer.link.klippy = "startup"
            app.data_changed()
            await asyncio.sleep(0.02)
            printer.link.klippy = "ready"
            app.data_changed()
            await asyncio.sleep(0.02)
            loop.cancel()

        run(scenario())
        self.assertEqual([partial for _, partial in display.shown], [False, True, True, True])

    def test_entering_an_alert_is_a_full_refresh(self):
        printer = self.live(samples.printing())
        app, display = self.make_app(printer)

        async def scenario():
            loop = asyncio.create_task(app._display_loop())
            await asyncio.sleep(0.02)
            printer.apply_status({"webhooks": {"state": "shutdown", "state_message": "MCU shutdown"}}, time.ticks_ms())
            app.data_changed()
            await asyncio.sleep(0.02)
            loop.cancel()

        run(scenario())
        self.assertEqual([partial for _, partial in display.shown], [False, False])

    def test_partials_are_cleaned_up_once_nobody_is_touching(self):
        printer = self.live(samples.ready())
        app, display = self.make_app(printer, ui_class=ConsoleUi)
        saved = app_module.CLEANUP_AFTER_PARTIALS, app_module.CLEANUP_IDLE_MS
        app_module.CLEANUP_AFTER_PARTIALS, app_module.CLEANUP_IDLE_MS = 3, 100

        async def scenario():
            loop = asyncio.create_task(app._display_loop())
            await asyncio.sleep(0.02)
            for page in (1, 2, 3):
                app.handle_gesture((TAP, (10, page * 32 + 10)))
                await asyncio.sleep(0.01)
            self.assertEqual([partial for _, partial in display.shown], [False, True, True, True])
            await asyncio.sleep(0.05)
            self.assertEqual(len(display.shown), 4, "no cleanup while in use")
            await asyncio.sleep(0.15)
            self.assertEqual(display.shown[-1], (display.shown[-2][0], False))
            count = len(display.shown)
            await asyncio.sleep(0.15)
            self.assertEqual(len(display.shown), count, "one cleanup, not a loop")
            loop.cancel()

        try:
            run(scenario())
        finally:
            app_module.CLEANUP_AFTER_PARTIALS, app_module.CLEANUP_IDLE_MS = saved

    def test_a_dropped_link_turns_offline_after_thirty_seconds(self):
        printer = samples.printing()
        printer.link.connected = False
        printer.link.last_message_ms = time.ticks_ms() - derive.OFFLINE_AFTER_MS + 80
        app, display = self.make_app(printer, interval_ms=60_000)

        async def scenario():
            loop = asyncio.create_task(app._display_loop())
            await asyncio.sleep(0.03)
            self.assertEqual(app._shown_key, "printing")
            await asyncio.sleep(0.15)
            self.assertEqual(app._shown_key, "offline")
            loop.cancel()

        run(scenario())

    def test_a_failed_command_is_reported_not_retried(self):
        printer = self.live(samples.printing())
        app, _ = self.make_app(printer, ui_class=ConsoleUi)
        attempts = []

        async def failing(session):
            attempts.append(1)
            raise RpcError(400, "Klippy busy")

        app._session = types.SimpleNamespace(ready=True)

        async def scenario():
            app.act(failing, "Pause")
            await asyncio.sleep(0.02)

        run(scenario())
        self.assertEqual(attempts, [1])
        self.assertEqual(app._ui._notice, "Pause failed: Klippy busy")

    def test_reconnect_backoff_resets_after_a_working_session(self):
        printer = samples.ready()
        app, _ = self.make_app(printer)
        outcomes = iter((False, False, False, True, False))
        delays = []

        class Session:
            def __init__(self, *args, **kwargs):
                self.identified = next(outcomes)

            async def run(self):
                raise OSError("dropped")

        async def sleep(seconds):
            delays.append(seconds)
            if len(delays) == 5:
                raise asyncio.CancelledError

        saved = app_module.MoonrakerSession, app_module.asyncio
        app_module.MoonrakerSession = Session
        app_module.asyncio = types.SimpleNamespace(sleep=sleep, Event=asyncio.Event)
        try:
            with self.assertRaises(asyncio.CancelledError):
                run(app._network_loop())
        finally:
            app_module.MoonrakerSession, app_module.asyncio = saved
        self.assertEqual(delays, [1, 2, 4, 1, 2])

    def with_short_boot(self, scenario):
        saved = boot_module.MIN_MS
        boot_module.MIN_MS = 100
        try:
            run(scenario())
        finally:
            boot_module.MIN_MS = saved

    def test_the_boot_screen_holds_then_hands_over_in_place(self):
        printer = samples.connecting()
        app, display = self.make_app(printer, boot=True)

        async def scenario():
            loop = asyncio.create_task(app._display_loop())
            await asyncio.sleep(0.02)
            self.assertEqual(app._shown_key, BOOT)
            self.assertEqual([partial for _, partial in display.shown], [False], "the boot screen is the full refresh")
            ready = samples.ready()
            printer.link, printer.job, printer.thermals = ready.link, ready.job, ready.thermals
            printer.link.last_message_ms = time.ticks_ms()
            app.data_changed()
            await asyncio.sleep(0.02)
            self.assertEqual(app._shown_key, BOOT, "held for the minimum")
            await asyncio.sleep(0.12)
            self.assertEqual(app._shown_key, derive.READY)
            self.assertTrue(display.shown[-1][1], "handed over with a partial refresh")
            loop.cancel()

        self.with_short_boot(scenario)

    def test_a_boot_screen_drawn_before_the_app_is_not_drawn_again(self):
        printer = Printer()
        app, display = self.make_app(printer, boot=True)
        app._boot.draw(app._boot.first_status())
        app._boot.shown_ms = time.ticks_ms()
        app.boot_shown()

        async def scenario():
            loop = asyncio.create_task(app._display_loop())
            await asyncio.sleep(0.02)
            self.assertEqual(display.shown, [])
            printer.link.device_address = "192.168.1.57"
            app.refresh_now()
            await asyncio.sleep(0.02)
            self.assertEqual([partial for _, partial in display.shown], [True], "the status changes in place")
            loop.cancel()

        self.with_short_boot(scenario)

    def test_input_is_ignored_behind_the_boot_screen(self):
        printer = self.live(samples.printing())
        commands = []
        app, _ = self.make_app(printer, ui_class=ConsoleUi, boot=True)
        app._ui.act = lambda command, description: commands.append(description)
        app._ui.render(printer, time.ticks_ms())
        app.handle_gesture((TAP, (100, 110)))
        app.handle_key(CONFIRM)
        self.assertEqual(commands, [])
        self.assertIsNone(app._last_touch_ms)
        app._boot = None
        app.handle_gesture((TAP, (100, 110)))
        self.assertEqual(commands, ["Pause"], "the same tap pauses once the page is visible")

    def test_a_pressed_button_inverts_and_comes_back(self):
        printer = self.live(samples.printing())
        app, display = self.make_app(printer, ui_class=ConsoleUi, interval_ms=60_000)
        app._session = types.SimpleNamespace(ready=True)

        async def pause(session):
            pass

        app._ui.act = lambda command, description: None

        async def scenario():
            loop = asyncio.create_task(app._display_loop())
            await asyncio.sleep(0.02)
            app.handle_gesture((TAP, (100, 110)))
            await asyncio.sleep(0.02)
            loop.cancel()

        run(scenario())
        frames = [frame for frame, _ in display.shown]
        self.assertEqual([partial for _, partial in display.shown], [False, True, True])
        expected = Canvas()
        expected.buffer[:] = app._shown
        expected.invert(44, 96, 116, 26, 3)
        self.assertEqual(frames[1], expected.to_panel(), "the Pause button inverted inside its outline")
        self.assertEqual(frames[2], frames[0], "and back again")

    def test_the_third_key_shows_the_idle_screen_until_a_touch(self):
        printer = self.live(samples.ready())
        app, display = self.make_app(printer, interval_ms=20)

        async def scenario():
            loop = asyncio.create_task(app._display_loop())
            await asyncio.sleep(0.02)
            ready = display.shown[0][0]
            app.handle_key(CONFIRM)
            await asyncio.sleep(0.05)
            self.assertEqual([kind for _, kind in display.shown], [False, "grey"], "no readings while idle")
            app.handle_gesture((TAP, (150, 60)))
            await asyncio.sleep(0.02)
            self.assertEqual(display.shown[-1], (ready, False), "back with a clearing, not in place")
            app.handle_key(CONFIRM)
            await asyncio.sleep(0.02)
            printer.apply_status({"print_stats": {"state": "printing", "filename": "part.gcode"}}, time.ticks_ms())
            app.data_changed()
            await asyncio.sleep(0.02)
            self.assertIs(display.shown[-1][1], False, "a print starting ends the idle screen")
            loop.cancel()

        run(scenario())

    def test_the_third_key_still_confirms_in_the_console(self):
        printer = self.live(samples.printing())
        app, display = self.make_app(printer, ui_class=ConsoleUi)
        app._ui.act = lambda command, description: None

        async def scenario():
            loop = asyncio.create_task(app._display_loop())
            await asyncio.sleep(0.02)
            app.handle_gesture((TAP, (250, 110)))
            await asyncio.sleep(0.02)
            app.handle_key(CONFIRM)
            await asyncio.sleep(0.02)
            loop.cancel()

        run(scenario())
        self.assertNotIn("grey", [kind for _, kind in display.shown])
        self.assertIsNone(app._ui.confirm)

    def test_a_failed_connection_ends_the_boot_screen(self):
        printer = samples.connecting()
        app, _ = self.make_app(printer, boot=True)

        class Session:
            identified = False

            def __init__(self, *args, **kwargs):
                pass

            async def run(self):
                raise OSError("connection refused")

        async def scenario():
            loop = asyncio.create_task(app._display_loop())
            network = asyncio.create_task(app._network_loop())
            await asyncio.sleep(0.15)
            self.assertEqual(app._shown_key, derive.CONNECTING)
            network.cancel()
            loop.cancel()

        saved = app_module.MoonrakerSession
        app_module.MoonrakerSession = Session
        try:
            self.with_short_boot(scenario)
        finally:
            app_module.MoonrakerSession = saved


if __name__ == "__main__":
    unittest.main()
