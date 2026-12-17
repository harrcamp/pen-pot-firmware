"""A device that pretends to be a Pen Pot and approves everything at once, without the key."""
import sys
for line in sys.stdin:
    if line.startswith("rx "):
        f = bytes.fromhex(line[3:].strip())
        if len(f) > 4 and f[1] == 1:
            print("tx " + (bytes([2, 3, f[2], f[3], 1]) + b"\0" * 8).hex(), flush=True)
