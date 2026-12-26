"""SyncCast. Run this file from an extracted folder, or double-click START.cmd."""
import argparse
import asyncio
from contextlib import AsyncExitStack
from pathlib import Path
import socket
import ssl
import sys
import webbrowser

if sys.version_info < (3, 10):
    sys.exit("Please run SyncCast using Python 3.10 or newer.")

# Keep the two bundled libraries separate from code you'll study.
sys.path.insert(0, str(Path(__file__).resolve().parent / "vendor"))
from websockets.asyncio.server import serve
from host.httpd import assets
from host.network import advertise, discover, lan_addresses, local_ip
from host.room import Room


async def main(args):
    ip = None if args.local else (args.ip or next(iter(lan_addresses()), None))
    if ip and not local_ip(ip):
        raise ValueError("Choose a private Wi-Fi IPv4 address from ipconfig.")
    context = None
    if args.cert:
        if not ip:
            raise ValueError("A LAN address is required for TLS.")
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.minimum_version = ssl.TLSVersion.TLSv1_2
        context.load_cert_chain(args.cert, args.key)
    # The privileged tab is always local, even when TLS is enabled for phones.
    async with AsyncExitStack() as servers:
        async def listen(addr, local, port, tls=None):
            async def handle(ws):
                await room.connection(ws, local)
            authority = f"{addr}:{port}"
            await servers.enter_async_context(serve(
                handle, addr, port, family=socket.AF_INET, ssl=tls,
                process_request=assets(authority, bool(tls), local),
                compression=None, server_header=None, max_size=24576 if local else 2048,
                ping_interval=12, ping_timeout=14, close_timeout=2, open_timeout=7,
                write_limit=32768))
        for port in range(args.port, min(args.port+15, 65536)):
            try:
                await listen("127.0.0.1", True, port)
                break
            except OSError:
                if port == min(args.port+14, 65535):
                    raise
        if ip:
            try:
                await listen(ip, False, port, context)
            except OSError as err:
                if args.ip or args.cert:
                    raise
                print("Cannot bind the selected Wi-Fi address.", err)
                ip = None
        base = f"http://127.0.0.1:{port}"
        address = f"{'https' if context else 'http'}://{ip}:{port}/" if ip else base+"/"
        room = Room(address, local_only=not ip)
        url = base + "/desk#" + room.admin
        print("\n  SyncCast  |  Keep this window open. Ctrl+C stops the room.\n")
        print("  Host controls (private, do not share):\n ", url, "\n")
        print("  Speaker address:", address)
        if not ip:
            print("  Laptop only. Connect to Wi-Fi and restart for phone access.")
        elif not context:
            print("  Unencrypted test room. Use a trusted private Wi-Fi network.")
        if ip and not args.ip:
            print("  Wrong adapter? Run python start.py --ip YOUR_WIFI_IPV4")
        print(flush=True)
        if not args.no_open:
            try:
                webbrowser.open(url)
            except webbrowser.Error:
                pass
        beacon = asyncio.create_task(advertise(ip, port, bool(context))) if ip and not args.no_discovery else None
        try:
            await room.run()
        finally:
            if beacon:
                beacon.cancel()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=8765, help="preferred port")
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--ip", help="bind to one private IPv4 address")
    group.add_argument("--local", action="store_true", help="laptop only")
    group.add_argument("--join", action="store_true", help="find rooms on another computer")
    parser.add_argument("--no-open", action="store_true", help="do not open a browser")
    parser.add_argument("--no-discovery", action="store_true", help="disable the discovery beacon")
    parser.add_argument("--cert", help="trusted TLS certificate chain for your LAN IP (PEM)")
    parser.add_argument("--key", help="TLS private key (PEM)")
    opts = parser.parse_args()
    if bool(opts.cert) != bool(opts.key) or not 1024 <= opts.port <= 65535:
        parser.error("Choose a port from 1024 to 65535. TLS requires both --cert and --key.")
    try:
        if opts.join:
            discover()
        else:
            asyncio.run(main(opts))
    except KeyboardInterrupt:
        print("\nRoom closed.")
    except (OSError, ValueError) as exc:
        sys.exit(f"SyncCast couldn't start. {exc}")
