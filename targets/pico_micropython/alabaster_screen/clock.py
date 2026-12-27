"""Wall-clock time from NTP, shown in a POSIX time-zone rule.

MicroPython has no time-zone database, so the zone is a POSIX TZ string such
as "CET-1CEST,M3.5.0,M10.5.0/3": the standard offset, the daylight-saving
offset, and the rules for when daylight saving starts and ends.
"""

import time


WEEKDAYS = ("Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun")

# time.time() counts from 2000 on some MicroPython ports and 1970 on others;
# Moonraker reports Unix time.
_UNIX_OFFSET = 0 if time.gmtime(0)[0] == 1970 else 946_684_800


def days_from_civil(year, month, day):
    """Days since 1970-01-01 for a proleptic Gregorian date."""
    year -= month <= 2
    era = (year if year >= 0 else year - 399) // 400
    year_of_era = year - era * 400
    day_of_year = (153 * (month + (-3 if month > 2 else 9)) + 2) // 5 + day - 1
    day_of_era = year_of_era * 365 + year_of_era // 4 - year_of_era // 100 + day_of_year
    return era * 146_097 + day_of_era - 719_468


def civil_from_days(days):
    """(year, month, day) for days since 1970-01-01."""
    days += 719_468
    era = (days if days >= 0 else days - 146_096) // 146_097
    day_of_era = days - era * 146_097
    year_of_era = (day_of_era - day_of_era // 1460 + day_of_era // 36_524 - day_of_era // 146_096) // 365
    day_of_year = day_of_era - (365 * year_of_era + year_of_era // 4 - year_of_era // 100)
    month_index = (5 * day_of_year + 2) // 153
    day = day_of_year - (153 * month_index + 2) // 5 + 1
    month = month_index + (3 if month_index < 10 else -9)
    return year_of_era + era * 400 + (month <= 2), month, day


def _days_in_month(year, month):
    if month == 12:
        return 31
    return days_from_civil(year, month + 1, 1) - days_from_civil(year, month, 1)


class TimeZone:
    def __init__(self, rule):
        self._rule = rule
        text = rule.strip()
        index, _ = _parse_name(text, 0)
        offset, index = _parse_offset(text, index)
        self._standard = -offset
        self._daylight = None
        if index == len(text):
            return
        index, _ = _parse_name(text, index)
        if index < len(text) and text[index] != ",":
            offset, index = _parse_offset(text, index)
            self._daylight = -offset
        else:
            self._daylight = self._standard + 3600
        if index >= len(text) or text[index] != ",":
            raise ValueError("TIMEZONE needs daylight-saving dates, as in CET-1CEST,M3.5.0,M10.5.0/3")
        start, end = text[index + 1:].split(",")
        self._start = _parse_date_rule(start)
        self._end = _parse_date_rule(end)

    def offset(self, unix):
        """Seconds east of UTC at the Unix time given."""
        if self._daylight is None:
            return self._standard
        year = civil_from_days((unix + self._standard) // 86_400)[0]
        start = _rule_instant(year, self._start) - self._standard
        end = _rule_instant(year, self._end) - self._daylight
        if start < end:
            in_daylight = start <= unix < end
        else:
            in_daylight = not end <= unix < start
        return self._daylight if in_daylight else self._standard

    def local(self, unix):
        """(year, month, day, hour, minute, weekday) with Monday as 0."""
        local = unix + self.offset(unix)
        days, seconds = divmod(local, 86_400)
        year, month, day = civil_from_days(days)
        return year, month, day, seconds // 3600, seconds % 3600 // 60, (days + 3) % 7


def _parse_name(text, index):
    if index < len(text) and text[index] == "<":
        end = text.index(">", index)
        return end + 1, text[index + 1:end]
    start = index
    while index < len(text) and text[index].isalpha():
        index += 1
    if index - start < 3:
        raise ValueError("invalid TIMEZONE %r" % text)
    return index, text[start:index]


def _parse_offset(text, index):
    sign = 1
    if index < len(text) and text[index] in "+-":
        sign = -1 if text[index] == "-" else 1
        index += 1
    seconds, index = _parse_clock(text, index)
    return sign * seconds, index


def _parse_clock(text, index):
    parts = []
    while True:
        start = index
        while index < len(text) and text[index].isdigit():
            index += 1
        if start == index:
            raise ValueError("invalid time in TIMEZONE %r" % text)
        parts.append(int(text[start:index]))
        if len(parts) < 3 and index < len(text) and text[index] == ":":
            index += 1
            continue
        break
    while len(parts) < 3:
        parts.append(0)
    return parts[0] * 3600 + parts[1] * 60 + parts[2], index


def _parse_date_rule(text):
    parts = text.split("/", 1)
    date = parts[0]
    at = parts[1] if len(parts) > 1 else ""
    if not date.startswith("M"):
        raise ValueError("TIMEZONE dates must use the Mm.w.d form")
    month, week, weekday = (int(part) for part in date[1:].split("."))
    if not (1 <= month <= 12 and 1 <= week <= 5 and 0 <= weekday <= 6):
        raise ValueError("invalid TIMEZONE date %r" % text)
    seconds = _parse_clock(at, 0)[0] if at else 7200
    return month, week, weekday, seconds


def _rule_instant(year, rule):
    """Seconds from the epoch, in the local clock the rule is written in."""
    month, week, weekday, seconds = rule
    first = days_from_civil(year, month, 1)
    first_weekday = (first + 4) % 7  # Sunday = 0
    day = 1 + (weekday - first_weekday) % 7 + (week - 1) * 7
    while day > _days_in_month(year, month):
        day -= 7
    return (first + day - 1) * 86_400 + seconds


class Clock:
    """Local time once NTP has answered; until then, no time at all."""

    def __init__(self, timezone, ntp_host="pool.ntp.org"):
        self.timezone = TimeZone(timezone) if isinstance(timezone, str) else timezone
        self.ntp_host = ntp_host
        self.synced = False

    def sync(self):
        """Set the RTC to UTC over NTP; raises OSError when the server does not answer."""
        import ntptime

        ntptime.host = self.ntp_host
        ntptime.settime()
        self.synced = True

    def now(self):
        """Unix time, or None before the first successful sync."""
        return int(time.time()) + _UNIX_OFFSET if self.synced else None

    def time_of_day(self, unix):
        local = self.timezone.local(int(unix))
        return "%02d:%02d" % (local[3], local[4])

    def moment(self, unix, now=None):
        """"14:05" today, otherwise "Tue 08:40"."""
        local = self.timezone.local(int(unix))
        text = "%02d:%02d" % (local[3], local[4])
        now = self.now() if now is None else now
        if now is not None and self.timezone.local(int(now))[:3] != local[:3]:
            return WEEKDAYS[local[5]] + " " + text
        return text


def duration(seconds):
    """"1h 12m", "12m", "<1m"."""
    if seconds is None:
        return "-"
    minutes = int(seconds + 30) // 60
    if minutes < 1:
        return "<1m"
    hours, minutes = divmod(minutes, 60)
    return "%dh %02dm" % (hours, minutes) if hours else "%dm" % minutes


def minutes(seconds):
    """"4 min", "1h 05m"."""
    whole = int(seconds) // 60
    return "%d min" % whole if whole < 60 else duration(seconds)
