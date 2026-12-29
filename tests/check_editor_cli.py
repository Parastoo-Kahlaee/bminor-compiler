"""End-to-end editor acceptance tests against the real semantic pipeline."""
import json
import random
from pathlib import Path
import subprocess
import sys
import tempfile

binary = str(Path(sys.argv[1]).resolve())
checks = 0


def run(args, source="", status=0):
    global checks
    result = subprocess.run([binary, *args], input=source.encode(), capture_output=True)
    assert result.returncode == status, (args, result.returncode, result.stderr.decode(errors="replace"))
    checks += 1
    return result


def query(mode, marked, status=0):
    offset = marked.index("|")
    prefix = marked[:offset]
    line = prefix.count("\n") + 1
    column = len(prefix.rsplit("\n", 1)[-1].encode()) + 1
    return json.loads(run([mode, str(line), str(column), "-"], marked.replace("|", "", 1), status).stdout)


# All stages remain available in one JSON array, with severity and byte spans.
damaged = '@; broken: ; wrong: integer = true; f: function void () = { x: integer; print x; print missing; }'
result = run(["--diagnostics", "-"], damaged, 1)
assert not result.stderr
diagnostics = json.loads(result.stdout)
assert {d["stage"] for d in diagnostics} == {"lexer", "parser", "resolver", "type", "flow"}
for d in diagnostics:
    assert {"severity", "message", "file", "line", "column", "length"} <= d.keys()
    assert d["severity"] in {"error", "warning", "info"}
    assert d["file"] == "<stdin>" and d["line"] > 0 and d["column"] > 0 and d["length"] >= 0
assert [(d["line"], d["column"]) for d in diagnostics] == sorted((d["line"], d["column"]) for d in diagnostics)

# Warnings and informational messages never fail the command.
warnings = 'x: integer; f: function void () = { x: integer; print x; unused: integer; }'
warning_diags = json.loads(run(["--diagnostics", "-"], warnings).stdout)
assert {d["severity"] for d in warning_diags} == {"warning", "info"}
assert {d["code"] for d in warning_diags} >= {"shadowing", "unused-variable", "use-before-initialization"}
assert any("related" in d for d in warning_diags)
assert not run(["--semantic-check", "-"], warnings).stdout

# Undefined names get one resolver diagnostic, without type/flow cascades.
undefined = json.loads(run(["--diagnostics", "-"], 'f: function void () = { print missing + 1; }', 1).stdout)
assert len(undefined) == 1 and undefined[0]["code"] == "undefined-symbol"
assert json.loads(run(["--diagnostics", "-"], "").stdout) == []

# Incomplete calls, statements, and missing braces preserve retained bindings.
r = query("--complete", 'z: boolean; a: integer; use: function void (x: boolean); f: function void (p: integer) = { local: integer; use(|', 1)
assert r["context"] == "argument" and r["expected_type"] == "boolean"
assert r["items"][0]["name"] == "z" and r["items"][0]["matches_expected"]
assert {"p", "local"} <= {i["name"] for i in r["items"]}
r = query("--complete", 'f: function void (parameter: integer) = { part: integer; par|', 1)
assert {i["name"] for i in r["items"]} == {"parameter", "part"}
assert r["prefix"] == "par" and r["replacement"]["length"] == 3
r = query("--complete", 'f: function void (p: integer) = { local: integer; print (lo|', 1)
assert {i["name"] for i in r["items"]} == {"local"}
assert query("--complete", "x: bo|", 1)["items"][0]["name"] == "boolean"
assert query("--complete", "f: function vo|", 1)["items"][0]["name"] == "void"
assert query("--complete", "x: integer; // x|")["items"] == []
for ending in ("\n", "\r", "\r\n"):
    assert query("--complete", "x: integer; // x|" + ending)["context"] == "none"
    assert query("--complete", 'x: integer; s: string = "unfinished|' + ending, 1)["context"] == "none"
assert query("--complete", "x: integer; // comment\n|")["items"][0]["name"] == "x"
assert query("--complete", "use: function void (b: boolean); f: function void () = { use( } |", 1)["expected_type"] is None

# Hover and completion agree on the shadowed symbol ID and real computed type.
marked = 'x: integer; f: function void () = { x: boolean = true; print |x; }'
h = query("--hover", marked)
c = query("--complete", marked)
x = next(i for i in c["items"] if i["name"] == "x")
assert h["symbol_id"] == x["symbol_id"] and h["type"] == "boolean" and h["declaration"]["column"] > 1
outer = query("--hover", '|x: integer; f: function void () = { x: boolean = true; print x; }')
assert outer["symbol_id"] != h["symbol_id"] and outer["type"] == "integer"
assert query("--hover", "x: integer|;") is None
assert query("--hover", "f: function void () = { print |missing; }", 1) is None
signature = query("--hover", "use: function integer (x: integer); f: function void () = { print |use(1); }")
assert signature["signature"] == signature["type"] and signature["kind"] == "function"

# Coordinate validation and option errors are command failures, not source errors.
for args in (["--complete", "0", "1", "-"], ["--hover", "-1", "1", "-"],
             ["--complete", "1", "999", "-"], ["--hover", "2", "1", "-"],
             ["--complete", "1"], ["--diagnostics", "--ast", "-"],
             ["--hover", "999999999999999999999999999", "1", "-"],
             ["--semantic-check", "-o", "x", "-"], ["--diagnostics", ""]):
    run(args, status=2)
assert json.loads(run(["--complete", "2", "2", "-"], "x: integer;\r\n\t").stdout)["items"][0]["name"] == "x"

# Keep Phase 1 --check independent of semantics and maintain render modes.
semantic_error = 'x: integer = true;'
run(["--check", "-"], semantic_error)
run(["--semantic-check", "-"], semantic_error, 1)
assert "Type" in run(["--ast", "-"], "x: integer;").stdout.decode()
assert "Identifier" in run(["--tokens", "-"], "x: integer;").stdout.decode()
assert "<!doctype html>" in run(["--format", "html", "-"], "x: integer;").stdout.decode().lower()

# JSON escaping uses JSON escapes, preserves Unicode paths, and protects source.
with tempfile.TemporaryDirectory() as temp:
    source = Path(temp) / 'نمونه.bminor'
    output = Path(temp) / 'diagnostics.json'
    source.write_text('f: function void () = { print missing; }', encoding="utf-8")
    run(["--diagnostics", "-o", str(output), str(source)], status=1)
    assert json.loads(output.read_text())[0]["file"] == str(source)
    run(["--diagnostics", "-o", str(source), str(source)], status=2)
    assert "missing" in source.read_text()
    # Control bytes in the filename must round-trip through standard json.loads.
    if sys.platform != "win32":
        unusual = Path(temp) / 'quote"tab\t.bminor'
        unusual.write_text('@;')
        assert json.loads(run(["--diagnostics", str(unusual)], status=1).stdout)[0]["file"] == str(unusual)

# Malformed and truncated input must still produce valid JSON, never a command
# failure/crash. This exercises the full real pipeline at varied byte positions.
randomizer = random.Random(20261229)
base = 'x: integer; use: function void (b: boolean); f: function void () = { flag: boolean = true; use(flag); print x; }\n'
for index in range(16):
    cut = randomizer.randrange(len(base))
    if index % 3 == 0:
        text = base[:cut]
    elif index % 3 == 1:
        text = base[:cut] + base[cut + 1:]
    else:
        text = base[:cut] + randomizer.choice(['(', '}', '"', '\x00', 'é']) + base[cut + 1:]
    offset = randomizer.randrange(len(text) + 1)
    prefix = text[:offset]
    line = prefix.count('\n') + 1
    column = len(prefix.rsplit('\n', 1)[-1].encode()) + 1
    for args in (["--diagnostics", "-"], ["--complete", str(line), str(column), "-"],
                 ["--hover", str(line), str(column), "-"]):
        result = subprocess.run([binary, *args], input=text.encode(), capture_output=True, timeout=10)
        assert result.returncode in (0, 1), (args, result.returncode, result.stderr)
        json.loads(result.stdout)
        checks += 1

print(f"PASS {checks} editor CLI invocations and JSON/semantic assertions")
