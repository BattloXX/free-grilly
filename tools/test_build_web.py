"""Tests for tools/build_web.py: python -m unittest discover -s tools -p "test_*.py"
They need Node.js and one `npm ci`."""
import importlib.util
import os
import re
import subprocess
import tempfile
import unittest
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("build_web", os.path.join(HERE, "build_web.py"))
build_web = importlib.util.module_from_spec(spec)
spec.loader.exec_module(build_web)


def write(folder, name, content):
    path = os.path.join(folder, name)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        f.write(content)


class InlinePageTest(unittest.TestCase):
    def test_inlines_stylesheet_and_scripts_in_order(self):
        with tempfile.TemporaryDirectory() as folder:
            write(folder, "index.html",
                  '<link rel="stylesheet" href="app.css">'
                  '<script src="js/a.js"></script><script src="js/b.js"></script>')
            write(folder, "app.css", "body{color:red}")
            write(folder, "js/a.js", "let a = 1;")
            write(folder, "js/b.js", "let b = 2;")

            page = build_web.inline_page(folder)

            self.assertEqual(page,
                             "<style>\nbody{color:red}\n</style>"
                             "<script>\nlet a=1;\n</script><script>\nlet b=2;\n</script>")

    def test_missing_file_fails(self):
        with tempfile.TemporaryDirectory() as folder:
            write(folder, "index.html", '<script src="js/missing.js"></script>')
            with self.assertRaises(FileNotFoundError):
                build_web.inline_page(folder)


class MinifyTest(unittest.TestCase):
    def minify(self, code, loader):
        return build_web.minify([{"code": code, "loader": loader}])[0]

    def test_js_loses_comments_and_shortens_local_names(self):
        code = self.minify("// header\nfunction area(width, height) {\n  // why\n  return width * height; // end\n}\n", "js")
        self.assertNotIn("//", code)
        self.assertNotIn("width", code)
        self.assertIn("function area(", code)

    def test_css_loses_comments_and_whitespace(self):
        code = self.minify("/* Cards */\n.card {\n  color: red; /* why */\n}\n", "css")
        self.assertEqual(code, ".card{color:red}")

    def test_text_stays_as_it_is(self):
        code = self.minify("const T = `20 \u00b0C\n  next`;", "js")
        self.assertIn("\u00b0C\n  next", code)

    def test_closing_script_tag_in_a_string_cannot_end_the_script(self):
        self.assertNotIn("</script>", self.minify('const T = "</script>";', "js"))

    def test_syntax_error_stops_the_build(self):
        with self.assertRaises(SystemExit):
            self.minify("const = 1;", "js")

    def test_missing_node_stops_the_build_with_a_hint(self):
        with mock.patch.object(build_web.subprocess, "run", side_effect=FileNotFoundError):
            with self.assertRaisesRegex(SystemExit, "npm ci"):
                self.minify("let a = 1;", "js")

    def test_names_shared_between_the_real_scripts_survive(self):
        web_dir = os.path.join(os.path.dirname(HERE), "web")
        page = build_web.inline_page(web_dir)
        names = []
        for script in re.findall(r'<script src="([^"]+)">', build_web.read(web_dir, "index.html")):
            names += re.findall(r"^(?:async )?(?:const|let|var|function|class) (\w+)", build_web.read(web_dir, script), flags=re.M)
        self.assertGreater(len(names), 10)
        for name in names:
            self.assertRegex(page, r"(?:const|let|var|function|class|,) ?%s\b" % name)

    def test_every_script_of_the_real_page_still_parses(self):
        page = build_web.inline_page(os.path.join(os.path.dirname(HERE), "web"))
        scripts = re.findall(r"<script>\n(.*?)\n</script>", page, flags=re.S)
        self.assertGreater(len(scripts), 10)
        with tempfile.TemporaryDirectory() as folder:
            for index, script in enumerate(scripts):
                path = os.path.join(folder, "script%d.js" % index)
                with open(path, "w", encoding="utf-8") as f:
                    f.write(script)
                result = subprocess.run(["node", "--check", path], capture_output=True, text=True)
                self.assertEqual(result.returncode, 0, result.stderr)


class HeaderTest(unittest.TestCase):
    def test_writes_bytes_length_and_quoted_etag(self):
        text = build_web.header(bytes([0x1f, 0x8b, 0x00]), "abc123", bytes([0x89, 0x50]))

        self.assertIn('const char WEB_APP_ETAG[] = "\\"abc123\\"";', text)
        self.assertIn("const size_t WEB_APP_GZ_LEN = 3;", text)
        self.assertIn("0x1f, 0x8b, 0x00,", text)
        self.assertIn("PROGMEM", text)

    def test_writes_touch_icon(self):
        text = build_web.header(bytes([0x1f]), "abc123", bytes([0x89, 0x50, 0x4e]))

        self.assertIn("const size_t WEB_TOUCH_ICON_LEN = 3;", text)
        self.assertIn("const uint8_t WEB_TOUCH_ICON[] PROGMEM = {\n    0x89, 0x50, 0x4e,\n};", text)


if __name__ == "__main__":
    unittest.main()
