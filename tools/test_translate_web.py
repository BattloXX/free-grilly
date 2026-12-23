"""Tests for tools/translate_web.py: python -m unittest discover -s tools -p "test_*.py"
They need Node.js and one `npm ci`."""
import gzip
import os
import shutil
import subprocess
import sys
import unittest
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import build_web  # noqa: E402
import translate_web  # noqa: E402

WEB_DIR = os.path.join(os.path.dirname(HERE), "web")


class TranslateTest(unittest.TestCase):
    TABLE = {"*": {"Save": "Speichern", "Name": "Titel"}, "a.js": {"Name": "Name (a)", "off": "aus"},
             "raw": {"a.js": {'x + " ago"': '"vor " + x'}}}

    def translate(self, source, name="a.js"):
        return translate_web.translate(name, source, self.TABLE)[0]

    def test_whole_strings_and_html_text_only(self):
        self.assertEqual(self.translate('f("Save", "Save all", Save, \'<b>Save</b>\')'),
                         'f("Speichern", "Save all", Save, \'<b>Speichern</b>\')')

    def test_file_wins_over_all_files(self):
        self.assertEqual(self.translate('"Name"'), '"Name (a)"')
        self.assertEqual(self.translate('"Name" "off"', "b.js"), '"Titel" "off"')

    def test_raw_fragment(self):
        self.assertEqual(self.translate('return x + " ago";'), 'return "vor " + x;')

    def test_unknown_language_stops_the_build(self):
        with mock.patch.dict(os.environ, {"GRILLY_LANG": "xx"}), self.assertRaises(SystemExit):
            translate_web.translated(WEB_DIR)

    def test_english_uses_the_sources(self):
        with mock.patch.dict(os.environ, {"GRILLY_LANG": "en"}):
            self.assertEqual(translate_web.translated(WEB_DIR), WEB_DIR)


class GermanPageTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with mock.patch.dict(os.environ, {"GRILLY_LANG": "de"}), mock.patch("builtins.print"):
            cls.web_dir = translate_web.translated(WEB_DIR)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(os.path.dirname(cls.web_dir))

    def run_js(self, script, *files):
        """The files as one script, like in the page, then script; returns what it logs"""
        code = "".join(build_web.read(self.web_dir, "js/" + name) + "\n" for name in files) + script
        result = subprocess.run(["node", "-"], input=code.encode("utf-8"), capture_output=True)
        self.assertEqual(result.returncode, 0, result.stderr.decode("utf-8", "replace"))
        return result.stdout.decode("utf-8").strip()

    def test_page_minifies_and_fits(self):
        page = build_web.inline_page(self.web_dir)
        self.assertIn('<html lang="de">', page)
        self.assertIn("Einstellungen", page)
        self.assertLess(len(gzip.compress(page.encode("utf-8"), 9)), build_web.MAX_GZIP_BYTES)

    def test_values_the_page_compares_stay_english(self):
        self.assertEqual(self.run_js("console.log(Format.battery(80).level, Format.eta(4800), Format.ago(300))", "format.js"),
                         "good fertig in ~1h 20m vor 5m")

    def test_hidden_preset_ids_stay_the_same(self):
        ids = "console.log(Presets.LIST.map((p) => p.id).join())"
        english = subprocess.run(["node", "-"], input=(build_web.read(WEB_DIR, "js/presets.js") + "\n" + ids).encode("utf-8"),
                                 capture_output=True).stdout.decode("utf-8").strip()
        self.assertIn("steak-medium-rare", english)
        self.assertEqual(self.run_js(ids, "format.js", "presets.js"), english)

    def test_error_of_the_grill(self):
        script = 'console.log(Api.errorText(409, "The grill isn\'t connected to WiFi"), "|", Api.errorText(400, "Something else went wrong"))'
        self.assertEqual(self.run_js(script, "format.js", "api.js"),
                         "Der Grill ist nicht mit dem WLAN verbunden | Something else went wrong")


if __name__ == "__main__":
    unittest.main()
