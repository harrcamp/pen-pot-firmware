"""Bridge tests: the wire format against the real C code, pairing, and the whole hook against a
simulated cup (tools/cup_sim, built from the firmware's own button, queue and link code).
Run from the repo root after `make sim`:  python3 bridge/tests/test_bridge.py"""
import json, os, stat, subprocess, sys, tempfile, time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
PLUGIN = os.path.join(ROOT, "bridge", "claude-code")
sys.path.insert(0, PLUGIN)
import pen_pot_protocol as P  # noqa: E402

SIM = os.path.join(ROOT, "tools", "cup_sim")
FAKE = f"{sys.executable} {os.path.join(ROOT, 'bridge', 'tests', 'fake_cup.py')}"
TMP = tempfile.mkdtemp()
DATA = os.path.join(TMP, "plugin-data")            # stands in for ${CLAUDE_PLUGIN_DATA}
CUPKEY = os.path.join(TMP, "cup-key.hex")          # the simulated cup's own flash
checks = fails = 0


def check(cond, what):
    global checks, fails
    checks += 1
    if not cond:
        fails += 1
        print("FAIL", what)


def launch(args, stdin, sim_cmd, extra_env=None, timeout=90):
    env = dict(os.environ, PENPOT_SIM=sim_cmd, CLAUDE_PLUGIN_DATA=DATA, PENPOT_SIM_SEED="1")
    env.update(extra_env or {})
    t = time.time()
    r = subprocess.run(["sh", os.path.join(PLUGIN, "bin", "pen-pot-hook")] + args, input=stdin,
                       capture_output=True, text=True, env=env, timeout=timeout)
    return r, time.time() - t


def hook(event, script, timeout=None, sim=None):
    with tempfile.NamedTemporaryFile("w", suffix=".txt", delete=False, dir=TMP) as f:
        f.write(script)
    extra = {"PENPOT_TIMEOUT": str(timeout)} if timeout else {}
    r, dt = launch(["hook"], json.dumps(event), sim or f"{SIM} {f.name} {CUPKEY}", extra)
    out = json.loads(r.stdout) if r.stdout.strip() else None
    return r, dt, (out or {}).get("hookSpecificOutput", {}).get("decision", {}).get("behavior")


EVENT = {"session_id": "abc", "cwd": "/Users/harry/code/pen-pot", "permission_mode": "default",
         "hook_event_name": "PermissionRequest", "tool_name": "Bash",
         "tool_input": {"command": "git push origin main", "description": "Push"}}
APPROVE = "300 press orange\n1500 release orange\n"                       # held 1.2 s
DENY = "300 press orange\n380 release orange\n500 press orange\n580 release orange\n"

# --- protocol, and agreement with the C side ---
check(P.code_from_random(bytes.fromhex("deadbeef01234567")) == "7BH6J0WXYDBX", "pairing code matches the firmware")
check(P.normalize_code("7bh6-j0wx ydbx") == "7BH6J0WXYDBX" and P.normalize_code("7BH6JOWXYDBX") == "7BH6J0WXYDBX", "typing is forgiving")
key = os.urandom(32)
f1 = P.encode_request(key, 7, 45, "s", "Run a command", "ls")
f2 = P.encode_request(key, 7, 45, "s", "Run a command", "rm -rf ~")
import hashlib  # noqa: E402
v1 = bytes([2, 3, 7, 0, 1]) + P.tag(key, "ver", hashlib.sha256(f1).digest(), bytes([2, 3, 7, 0, 1]))
check(P.decode_verdict(key, f1, v1) == P.APPROVE, "signed verdict accepted")
check(P.decode_verdict(key, f2, v1) is None, "a verdict can't be replayed onto a different request with the same id")
check(P.decode_verdict(os.urandom(32), f1, v1) is None, "wrong key rejected")
check(P.decode_verdict(key, f1, bytes([2, 3, 7, 0, 1]) + b"\0" * 8) is None, "unsigned verdict rejected")
d, cut = P.fit("é" * 300, P.DETAIL_MAX)
check(cut and len(d) <= P.DETAIL_MAX and d.decode().endswith("…"), "utf-8 safe truncation, flagged as cut")
check(P.encode_request(key, 1, 9, "s", "t", "x" * 500)[4] == P.FLAG_CUT, "cut flag set in the frame")
check(P.describe(dict(EVENT, tool_name="AskUserQuestion")) is None, "questions are left to the screen")

# --- not paired: the hook never even looks for a cup ---
r, dt, b = hook(EVENT, APPROVE)
check(b is None and dt < 2, f"unpaired: no answer, instantly ({dt:.1f}s)")

# --- pairing ---
r, _ = launch(["pair", "0000-0000-00AA"], "", f"{SIM} /dev/null {CUPKEY}", {"PENPOT_SIM_PAIRING": "1"})
check(r.returncode == 1 and "didn't match" in r.stdout and not os.path.exists(os.path.join(DATA, "cup.json")), f"wrong code refused ({r.stdout.strip()})")
r, _ = launch(["pair", "7BH6", "J0WX", "YDBX"], "", f"{SIM} /dev/null {CUPKEY}")
check(r.returncode == 1 and "showing a code" in r.stdout, "cup not in pairing mode: nothing happens")
r, _ = launch(["pair", "--data", DATA, "7bh6", "j0wx", "ydbx"], "", f"{SIM} /dev/null {CUPKEY}", {"PENPOT_SIM_PAIRING": "1"})
state = os.path.join(DATA, "cup.json")
check(r.returncode == 0 and "Paired" in r.stdout and os.path.exists(state), f"right code pairs ({r.stdout.strip()})")
check(stat.S_IMODE(os.stat(state).st_mode) == 0o600, "key file is private to you")
with open(state) as f, open(CUPKEY) as g:
    check(json.load(f)["key"] == g.read().strip(), "computer and cup hold the same key")

# --- the whole hook against the paired cup ---
r, dt, b = hook(EVENT, APPROVE)
check(b == "allow", f"hold orange -> allow ({r.stdout!r} {r.stderr[-300:]!r})")
r, dt, b = hook(EVENT, DENY)
check(b == "deny", "tap orange twice -> deny")
r, dt, b = hook(EVENT, "300 press orange\n380 release orange\n", timeout=5)
check(b is None and r.stdout.strip() == "" and dt < 9, f"a stray tap -> no answer ({dt:.1f}s)")
r, dt, b = hook(EVENT, "300 press orange\n1100 release orange\n", timeout=5)
check(b is None, "let go at 0.8 s -> no answer")
r, dt, b = hook(EVENT, "", timeout=5)
check(b is None and r.returncode == 0 and 4.5 < dt < 9, f"nobody touches it -> no answer after ~5 s ({dt:.1f}s)")
r, dt, b = hook(dict(EVENT, tool_name="AskUserQuestion"), APPROVE)
check(b is None and dt < 2, "AskUserQuestion is never sent to the cup")

LONG = dict(EVENT, tool_input={"command": "x" * 290 + " && rm -rf ~/important"})     # 3 pages
r, dt, b = hook(LONG, APPROVE, timeout=5)
check(b is None, "long command: holding orange on page 1 does nothing")
SCROLLED = "200 press silver\n260 release silver\n700 press silver\n760 release silver\n1200 press orange\n2400 release orange\n"
r, dt, b = hook(LONG, SCROLLED)
check(b == "allow", "long command: scroll to the end, then hold -> allow")
TOO_LONG = dict(EVENT, tool_input={"command": "y" * 600})
r, dt, b = hook(TOO_LONG, "200 press silver\n260 release silver\n700 press silver\n760 release silver\n1200 press silver\n1260 release silver\n1700 press silver\n1760 release silver\n2200 press orange\n3400 release orange\n", timeout=6)
check(b is None, "too long to show in full: never approvable on the cup")
r, dt, b = hook(TOO_LONG, DENY)
check(b == "deny", "...but deny still works")

# --- a device pretending to be the cup ---
r, dt, b = hook(EVENT, "", timeout=5, sim=FAKE)
check(b is None, "a fake cup that 'approves' without the key is ignored")

print(f"bridge: {checks} checks, {fails} failed")
sys.exit(1 if fails else 0)
