"""Talking to the cup: Bluetooth (bleak) or the simulator. Shared by the hook and the pair command.
SPDX-License-Identifier: MIT"""
import asyncio, json, os
import pen_pot_protocol as P


def state_path():
    return os.path.join(os.environ.get("CLAUDE_PLUGIN_DATA") or os.path.expanduser("~/.pen-pot"), "cup.json")


def load_state():
    try:
        with open(state_path()) as f:
            s = json.load(f)
        return s if s.get("key") and s.get("address") else None
    except (OSError, ValueError):
        return None


def save_state(address, name, key):
    p = state_path()
    os.makedirs(os.path.dirname(p), exist_ok=True)
    fd = os.open(p, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)   # the key is a secret: owner-only
    with os.fdopen(fd, "w") as f:
        json.dump({"address": address, "name": name, "key": key.hex()}, f)


class SimTransport:
    """tools/cup_sim over pipes. PENPOT_SIM is its command line."""
    address = "sim"

    def __init__(self, cmd):
        self.cmd, self.proc = cmd, None

    @staticmethod
    async def candidates(cmd, find_s):
        return [SimTransport(cmd)]

    async def open(self, find_s):
        self.proc = await asyncio.create_subprocess_exec(*self.cmd.split(), stdin=asyncio.subprocess.PIPE,
                                                         stdout=asyncio.subprocess.PIPE)
        return True

    async def send(self, frame):
        self.proc.stdin.write(b"rx " + frame.hex().encode() + b"\n")
        await self.proc.stdin.drain()

    async def receive(self, timeout_s):
        loop = asyncio.get_running_loop()
        end = loop.time() + timeout_s
        while loop.time() < end:
            try:
                line = await asyncio.wait_for(self.proc.stdout.readline(), end - loop.time())
            except asyncio.TimeoutError:
                return None
            if not line:
                return None
            if line.startswith(b"tx "):
                return bytes.fromhex(line[3:].strip().decode())
        return None

    async def close(self):
        if self.proc and self.proc.returncode is None:
            self.proc.terminate()
            await self.proc.wait()


class BleTransport:
    """Bluetooth LE via bleak (macOS CoreBluetooth, Windows WinRT, Linux BlueZ)."""

    def __init__(self, device):
        self.device, self.client, self.inbox = device, None, asyncio.Queue()
        self.address = getattr(device, "address", str(device))
        self.name = getattr(device, "name", None)

    @staticmethod
    async def candidates(_cmd, find_s):
        from bleak import BleakScanner
        found = await BleakScanner.discover(timeout=find_s, return_adv=True)
        return [BleTransport(d) for d, ad in found.values()
                if P.SERVICE_UUID in [u.lower() for u in (ad.service_uuids or [])]]

    @staticmethod
    async def by_address(address, find_s):
        from bleak import BleakScanner
        dev = await BleakScanner.find_device_by_address(address, timeout=find_s)
        return BleTransport(dev) if dev else None

    async def open(self, find_s):
        from bleak import BleakClient
        self.client = BleakClient(self.device)
        await asyncio.wait_for(self.client.connect(), find_s + 2)
        await self.client.start_notify(P.VERDICT_UUID, lambda _c, data: self.inbox.put_nowait(bytes(data)))
        return True

    async def send(self, frame):
        await self.client.write_gatt_char(P.REQUEST_UUID, frame, response=True)

    async def receive(self, timeout_s):
        try:
            return await asyncio.wait_for(self.inbox.get(), timeout_s)
        except asyncio.TimeoutError:
            return None

    async def close(self):
        if self.client is not None and self.client.is_connected:
            await self.client.disconnect()
