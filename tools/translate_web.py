"""Translates the web app at build time, from i18n/<language>.json.

The sources in web/ stay English and identical to upstream, so an upstream merge never conflicts with a
translation. A text that has no translation (yet) simply stays English.

    python3 tools/translate_web.py --check    lists texts that need a (new) translation after a merge

GRILLY_LANG=en in the environment builds the English firmware, the default is de.

The JSON file:
  "*"         texts replaced in every file
  "<file>"    texts replaced in that file only (they win over "*")
  "raw"       per file: source fragments replaced literally, for the few places where a text isn't enough
  "messages"  looked up while the page runs with de(): sentences from the firmware, names of presets

A text matches when it is a whole string literal or a whole piece of text between two HTML tags.
"""
import atexit
import json
import os
import re
import shutil
import sys
import tempfile

PROJECT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_LANGUAGE = "de"


def language():
    return os.environ.get("GRILLY_LANG", DEFAULT_LANGUAGE).strip().lower() or DEFAULT_LANGUAGE


def load(lang, folder=None):
    """The translations of a language, None for English."""
    if lang == "en":
        return None
    path = os.path.join(folder or os.path.join(PROJECT_DIR, "i18n"), lang + ".json")
    if not os.path.exists(path):
        raise SystemExit("translate_web: no translations for %r (%s)" % (lang, path))
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def js_string(text):
    return json.dumps(text, ensure_ascii=False).replace("</", "<\\/")


def translate(name, source, table):
    """Returns the translated source and the keys that were found in it."""
    found = set()
    for old, new in table.get("raw", {}).get(name, {}).items():
        if old in source:
            found.add(old)
            source = source.replace(old, new)

    texts = dict(table.get("*", {}))
    texts.update(table.get(name, {}))
    if texts:
        # One pass, longest first, so a translation is never translated again
        keys = "|".join(re.escape(key) for key in sorted(texts, key=len, reverse=True))

        def replace(match):
            found.add(match.group(0))
            return texts[match.group(0)]

        source = re.sub(r"(?<=[\"'>])(?:%s)(?=[\"'<])" % keys, replace, source)
    return source, found


def runtime(lang, table):
    """The script that goes in front of the first one: the de() lookup."""
    return ("const MESSAGES = %s;\n"
            "const de = (text) => (Object.prototype.hasOwnProperty.call(MESSAGES, text) ? MESSAGES[text] : text);\n"
            % js_string(table.get("messages", {})))


def files(web_dir):
    """index.html and the scripts it loads, by the name used in the JSON file -> path"""
    index = os.path.join(web_dir, "index.html")
    with open(index, encoding="utf-8") as f:
        scripts = re.findall(r'<script src="([^"]+)">', f.read())
    result = {"index.html": index}
    for script in scripts:
        result[os.path.basename(script)] = os.path.join(web_dir, *script.split("/"))
    return result


def translate_folder(web_dir, lang, table):
    """Translates the web folder in place. Returns the keys that no longer match anything."""
    used = {}
    first = True
    for name, path in files(web_dir).items():
        with open(path, encoding="utf-8") as f:
            source = f.read()
        source, found = translate(name, source, table)
        if name == "index.html":
            source = source.replace('<html lang="en">', '<html lang="%s">' % lang)
        elif first:
            source = runtime(lang, table) + source
            first = False
        used[name] = found
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(source)

    anywhere = set().union(*used.values())
    stale = ["*: " + key for key in table.get("*", {}) if key not in anywhere]
    for name, texts in list(table.items()) + list(table.get("raw", {}).items()):
        if name not in ("*", "raw", "messages", "ignore"):
            stale += ["%s: %s" % (name, key) for key in texts if key not in used.get(name, set())]
    return stale


def translated(web_dir):
    """Returns a translated copy of the web folder for the build, or the folder itself for English."""
    lang = language()
    table = load(lang)
    if table is None:
        return web_dir
    folder = tempfile.mkdtemp(prefix="grilly-web-")
    atexit.register(shutil.rmtree, folder, ignore_errors=True)
    copy = os.path.join(folder, "web")
    shutil.copytree(web_dir, copy, ignore=shutil.ignore_patterns("tests"))
    stale = translate_folder(copy, lang, table)
    print("translate_web: %s, %d outdated texts" % (lang, len(stale)) +
          (" (python3 tools/translate_web.py --check)" if stale else ""))
    return copy


def candidates(source):
    """Pieces of source that look like English text a person reads."""
    source = re.sub(r"^\s*//.*$|(?<=[;,{}) ])// .*$", "", source, flags=re.M)
    result = []
    for match in re.finditer(r'"([^"\n]*)"|>([^<>\'"\n]+)(?=[<\'])', source):
        text = match.group(1) if match.group(1) is not None else match.group(2)
        words = re.findall(r"[A-Za-z']{2,}", text)
        looks_like_code = re.search(r"[=\[\]{}#]|^[a-z-]+( [a-z-]+)*$|^\.|/|=>|\(\)", text)
        between_tags = match.group(2) is not None and re.fullmatch(r"[a-z ]+", text)
        if words and (between_tags or (not looks_like_code and re.search(r"[A-Z][a-z]| [a-z]", text))):
            result.append(text)
    return result


def check(web_dir):
    lang = language()
    table = load(lang)
    if table is None:
        raise SystemExit("translate_web: nothing to check for English")
    known = set(table.get("ignore", []))
    print("English texts without a translation (add them to i18n/%s.json, or to \"ignore\"):" % lang)
    for name, path in files(web_dir).items():
        with open(path, encoding="utf-8") as f:
            source = f.read()
        texts = {**table.get("*", {}), **table.get(name, {})}
        raw = table.get("raw", {}).get(name, {})
        for text in dict.fromkeys(candidates(source)):
            if (text not in texts and text not in known and text not in table.get("messages", {})
                    and not any(text in fragment for fragment in raw)):
                print("  %s: %s" % (name, text))
    copy = os.path.join(tempfile.mkdtemp(prefix="grilly-web-"), "web")
    shutil.copytree(web_dir, copy)
    print("Translations whose English text is gone:")
    for key in translate_folder(copy, lang, table):
        print("  " + key)
    shutil.rmtree(os.path.dirname(copy))


if __name__ == "__main__":
    if sys.argv[1:] != ["--check"]:
        raise SystemExit(__doc__)
    check(os.path.join(PROJECT_DIR, "web"))
