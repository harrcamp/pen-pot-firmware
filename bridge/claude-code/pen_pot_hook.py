"""Claude Code PermissionRequest hook: shows the request on the paired Pen Pot and waits for a button.

Silver scrolls, orange held for 1 s approves, orange tapped twice denies. If no cup is paired,
the cup is not nearby, or nobody answers in time, this prints nothing and Claude Code asks on
screen as usual: no answer is the default, never a deny. Every message is signed with the key
from pairing, so only your own cup can answer, and only for the exact request it showed.
SPDX-License-Identifier: MIT"""
import asyncio, json, os, random, signal, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pen_pot_protocol as P  # noqa: E402
import pen_pot_link as L      # noqa: E402

TIMEOUT_S = max(5, min(int(os.environ.get("PENPOT_TIMEOUT", "45")), 240))
FIND_S = float(os.environ.get("PENPOT_FIND_S", "4"))


def decision(behavior, message=None):
    d = {"behavior": behavior}
    if message:
        d["message"] = message
    return {"hookSpecificOutput": {"hookEventName": "PermissionRequest", "decision": d}}


async def run(event):
    what = P.describe(event)
    state = L.load_state()
    if what is None or state is None:                 # not paired yet: never look for a cup
        return None
    key = bytes.fromhex(state["key"])
    req_id = random.randrange(1, 0x10000)
    frame = P.encode_request(key, req_id, TIMEOUT_S, *what)
    sim = os.environ.get("PENPOT_SIM")
    t = L.SimTransport(sim) if sim else await L.BleTransport.by_address(state["address"], FIND_S)
    if t is None:
        return None                                   # cup not around: no answer, no delay
    verdict = None
    try:
        await t.open(FIND_S)
        await t.send(frame)
        loop = asyncio.get_running_loop()
        end = loop.time() + TIMEOUT_S
        while verdict is None and loop.time() < end:
            data = await t.receive(end - loop.time())
            if data is None:
                break
            verdict = P.decode_verdict(key, frame, data)   # anything unsigned or for another request is ignored
    finally:
        try:
            if verdict is None:                       # take it off the cup's screen
                await asyncio.wait_for(t.send(P.encode_cancel(key, req_id)), 2)
        except Exception:
            pass
        try:
            await asyncio.wait_for(t.close(), 3)
        except Exception:
            pass
    if verdict == P.APPROVE:
        return decision("allow")
    if verdict == P.DENY:
        return decision("deny", "Denied on the Pen Pot.")
    return None


def main():
    try:
        event = json.load(sys.stdin)
    except ValueError:
        return 0
    if event.get("hook_event_name") != "PermissionRequest":
        return 0
    loop = asyncio.new_event_loop()
    task = loop.create_task(run(event))
    for sig in (signal.SIGTERM, signal.SIGINT):       # Claude Code stopped waiting: clean up, say nothing
        try:
            loop.add_signal_handler(sig, task.cancel)
        except (NotImplementedError, RuntimeError):
            pass
    try:
        out = loop.run_until_complete(task)
    except (asyncio.CancelledError, Exception):
        out = None                                    # any failure means "no answer", never a deny
    if out:
        print(json.dumps(out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
