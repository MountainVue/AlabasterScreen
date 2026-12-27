import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / "scripts"))
from moonraker_conf import add, remove  # noqa: E402

ARGS = ("/home/pi/AlabasterScreen", "https://github.com/MountainVue/AlabasterScreen.git", "main")
BEFORE = "[server]\nport: 7125\n\n[update_manager KlipperScreen]\ntype: git_repo\nprimary_branch: master\n"


class MoonrakerConfTest(unittest.TestCase):
    def test_the_section_is_added_once(self):
        after = add(BEFORE, *ARGS)
        self.assertTrue(after.startswith(BEFORE))
        self.assertIn("\n\n[update_manager AlabasterScreen]\ntype: git_repo\npath: /home/pi/AlabasterScreen\n", after)
        self.assertEqual(add(after, *ARGS), after)

    def test_only_its_own_branch_follows_the_checkout(self):
        after = add(add(BEFORE, *ARGS[:2], "feature/x"), *ARGS)
        self.assertIn("primary_branch: main\nmanaged_services: AlabasterScreen", after)
        self.assertIn("primary_branch: master\n", after)

    def test_removing_it_restores_the_file(self):
        self.assertEqual(remove(add(BEFORE, *ARGS)), BEFORE)
        self.assertEqual(remove(BEFORE), BEFORE)

    def test_what_follows_the_section_is_kept(self):
        saved = "\n#*# <---- SAVE ---->\n[power light]\ntype: gpio\n"
        self.assertEqual(remove(add(BEFORE, *ARGS) + saved), BEFORE + saved)

    def test_a_file_without_a_final_newline(self):
        self.assertIn("port: 7125\n\n[update_manager", add("[server]\nport: 7125", *ARGS))

    def test_windows_line_endings_survive(self):
        text = add(BEFORE, *ARGS).replace("\n", "\r\n")
        self.assertEqual(add(text, *ARGS), text)


if __name__ == "__main__":
    unittest.main()
