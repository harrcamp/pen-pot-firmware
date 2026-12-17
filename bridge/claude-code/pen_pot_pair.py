"""Pair this computer with a Pen Pot.

On the cup, hold both buttons for 5 seconds: it shows a 12-character code. Then run
    /pen-pot:pair K7QM 2XRP 9DHT
The code never travels over the air. It proves this computer can see that cup's screen, so a
device that only pretends to be a Pen Pot can't pair, and can't approve anything later.
SPDX-License-Identifier: MIT"""
import asyncio, os, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pen_pot_protocol as P  # noqa: E402
import pen_pot_link as L      # noqa: E402

FIND_S = float(os.environ.get("PENPOT_FIND_S", "6"))


async def try_pair(t, code):
    hn = os.urandom(16)
    await t.open(FIND_S)
    try:
        await t.send(P.pair_start(hn))
        r = await t.receive(4)
        if not r or len(r) != 18 or r[1] != P.MSG_PAIR_NONCE:
            return None                               # not showing a code: not the cup you're holding
        cn = r[2:]
        key = P.derive_key(code, hn, cn)
        await t.send(P.pair_confirm(key, hn, cn))
        done = await t.receive(4)
        if done and done[1:2] == bytes([P.MSG_PAIR_FAIL]):
            return "wrong"
        return key if done and P.pair_done_ok(key, hn, cn, done) else None
    finally:
        await t.close()


async def main(argv):
    try:
        code = P.normalize_code(" ".join(argv))
    except ValueError as e:
        print(f"{e}\nOn the cup, hold both buttons for 5 seconds to show the code.")
        return 2
    sim = os.environ.get("PENPOT_SIM")
    found = await (L.SimTransport if sim else L.BleTransport).candidates(sim, FIND_S)
    if not found:
        print("No Pen Pot found nearby. Is Bluetooth on, and is the cup showing its code?")
        return 1
    wrong = False
    for t in found:
        result = await try_pair(t, code)
        if isinstance(result, bytes):
            L.save_state(t.address, getattr(t, "name", None), result)
            print("Paired. Claude Code's permission requests will now show on your Pen Pot.")
            return 0
        wrong = wrong or result == "wrong"
    print("That code didn't match. Check it on the cup's screen and try again (3 tries per code)."
          if wrong else "No Pen Pot nearby is showing a code. Hold both buttons for 5 seconds, then try again.")
    return 1


if __name__ == "__main__":
    sys.exit(asyncio.run(main(sys.argv[1:])))
