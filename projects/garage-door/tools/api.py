"""Talk to the garage-door device over the ESPHome native API, the same way Home Assistant does.

For testing before/without HA, and for agents (non-interactive, always exits). Run in this project's .venv.

  python tools/api.py --host garage-door.local list
  python tools/api.py --host 10.0.0.123 state            # current value of every entity
  python tools/api.py --host 10.0.0.123 watch 30         # print state changes for 30 s
  python tools/api.py --host 10.0.0.123 open|close       # cover commands. REAL DOOR MOVES if the relay is wired.

The API encryption key is read from secrets.yaml (api_key).
"""
from __future__ import annotations

import argparse
import asyncio
import re
import sys
from pathlib import Path

import aioesphomeapi

ROOT = Path(__file__).resolve().parent.parent


def api_key() -> str:
    m = re.search(r'^api_key:\s*"?([^"\s#]+)', (ROOT / "secrets.yaml").read_text(encoding="utf-8"), re.M)
    if not m:
        sys.exit("api_key not found in secrets.yaml")
    return m.group(1)


async def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--host", default="garage-door.local")
    ap.add_argument("--port", type=int, default=6053)
    ap.add_argument("cmd", choices=["list", "state", "watch", "open", "close"])
    ap.add_argument("seconds", nargs="?", type=float, default=15)
    a = ap.parse_args()

    cli = aioesphomeapi.APIClient(a.host, a.port, None, noise_psk=api_key())
    try:
        await asyncio.wait_for(cli.connect(login=True), timeout=15)
    except Exception as e:  # noqa: BLE001
        print(f"ERROR: could not connect to {a.host}:{a.port}: {type(e).__name__}: {e}", file=sys.stderr)
        return 2
    info = await cli.device_info()
    print(f"connected: {info.name}  ESPHome {info.esphome_version}  mac {info.mac_address}")
    entities, _ = await cli.list_entities_services()
    by_key = {e.key: e for e in entities}

    def describe(st) -> str:
        e = by_key.get(st.key)
        name = e.name if e else st.key
        if hasattr(st, "current_operation"):   # cover
            return f"{name}: position={st.position} operation={st.current_operation.name}"
        if hasattr(st, "state"):
            return f"{name}: {st.state}"
        return f"{name}: {st}"

    rc = 0
    if a.cmd == "list":
        for e in entities:
            print(f"  {type(e).__name__:22s} {e.name!r}  (key {e.key}, object_id {e.object_id})")
    elif a.cmd in ("state", "watch"):
        done = asyncio.Event()
        seen: set[int] = set()

        def on_state(st):
            seen.add(st.key)
            print(("  " if a.cmd == "state" else f"[{asyncio.get_event_loop().time() - t0:6.1f}s] ") + describe(st), flush=True)

        t0 = asyncio.get_event_loop().time()
        cli.subscribe_states(on_state)
        await asyncio.sleep(3 if a.cmd == "state" else a.seconds)
    else:
        key = next(e.key for e in entities if type(e).__name__ == "CoverInfo")
        cli.cover_command(key, command=aioesphomeapi.CoverCommand.OPEN if a.cmd == "open" else aioesphomeapi.CoverCommand.CLOSE)
        print(f"sent: {a.cmd}")
        await asyncio.sleep(1)
    await cli.disconnect()
    return rc


if __name__ == "__main__":
    sys.exit(asyncio.run(main()))
