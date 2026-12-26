"""Local IPv4 selection, QR rendering and optional desktop discovery."""
import asyncio
import ipaddress
import json
import socket
import time
import webbrowser

import qrencoder

GROUP, PORT = "239.255.54.37", 45837
RANGES = [ipaddress.ip_network(net) for net in
          ("192.168.0.0/16", "10.0.0.0/8", "172.16.0.0/12", "169.254.0.0/16")]


def local_ip(ip):
    try:
        return any(ipaddress.IPv4Address(ip) in net for net in RANGES)
    except ValueError:
        return False


def lan_addresses():
    found = []
    # UDP connect asks the OS for its preferred route. No packet is sent.
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as udp:
            udp.connect(("192.0.2.1", 80))
            found.append(udp.getsockname()[0])
    except OSError:
        pass
    try:
        found.extend(socket.gethostbyname_ex(socket.gethostname())[2])
    except OSError:
        pass
    return list(dict.fromkeys(x for x in found if local_ip(x)))


def qr_path(url):
    """Return an SVG path, never send the invitation to an online QR service."""
    qr = qrencoder.QRCode(None, qrencoder.QRErrorCorrectLevel.M)
    qr.addData(url)
    qr.make()
    size = qr.getModuleCount()
    path = "".join(f"M{x+4} {y+4}h1v1h-1z" for y in range(size)
                   for x in range(size) if qr.isDark(y, x))
    return {"size": size + 8, "path": path}


async def advertise(ip, port, secure):
    # Only a presence beacon. No join secret, names or audio.
    msg = json.dumps({"service": "SyncCast/1", "port": port, "tls": secure}).encode()
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
            sock.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_TTL, 1)
            sock.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_IF, socket.inet_aton(ip))
            sock.setblocking(False)
            while True:
                sock.sendto(msg, (GROUP, PORT))
                await asyncio.sleep(2)
    except OSError:
        print("Desktop discovery unavailable. QR and manual join still work.")


def discover():
    """Run on another computer. Never auto-open a URL supplied by a beacon."""
    seen = []
    print("Listening for local rooms for 5 seconds...")
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        sock.bind(("", PORT))
        membership = socket.inet_aton(GROUP) + socket.inet_aton("0.0.0.0")
        sock.setsockopt(socket.IPPROTO_IP, socket.IP_ADD_MEMBERSHIP, membership)
        sock.settimeout(0.5)
        end = time.monotonic() + 5
        while time.monotonic() < end:
            try:
                data, (ip, _) = sock.recvfrom(256)
                msg = json.loads(data)
                if (not local_ip(ip) or not isinstance(msg, dict)
                        or msg.get("service") != "SyncCast/1"):
                    continue
                port = msg.get("port")
                if type(port) is not int or not 1024 <= port <= 65535:
                    continue
                url = f"{'https' if msg.get('tls') else 'http'}://{ip}:{port}/"
                if url not in seen and len(seen) < 10:
                    seen.append(url)
                    print(len(seen), url)
            except (TimeoutError, ValueError, RecursionError):
                continue
    if not seen:
        print("No room heard. Use the address on the host screen.")
        return
    choice = input("Check the address on the host. Enter its number to open it, or Enter to cancel: ")
    if choice in [str(i+1) for i in range(len(seen))]:
        webbrowser.open(seen[int(choice)-1])
