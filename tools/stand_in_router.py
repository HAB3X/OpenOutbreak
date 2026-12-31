#!/usr/bin/env python3
"""A home with a router, and a player outside, all within the Linux machine (linux_vm.py): three network rooms of its own that nothing else in the machine sees. As root there:

    python3 tools/stand_in_router.py up        makes them: home (10.77.0.2), router (10.77.0.1 inside, 203.0.113.1 outside), away (203.0.113.9)
    python3 tools/stand_in_router.py down      takes them away
    ip netns exec router python3 tools/stand_in_router.py pmp|upnp      the router's program: opens doors when it is asked one of the two ways, and says so
    ip netns exec home ...                                          tests/router_test.c, which asks it

203.0.113 is a number that is kept for examples: it leads nowhere on the internet."""
import re
import select
import socket
import struct
import subprocess
import sys

INSIDE, OUTSIDE, HOME, AWAY = "10.77.0.1", "203.0.113.1", "10.77.0.2", "203.0.113.9"
ROOMS = ("home", "router", "away")


def run(command, must=True):
    return subprocess.run(command.split(), check=must, capture_output=not must)


def up():
    for room in ROOMS:
        run(f"ip netns add {room}")
        run(f"ip -n {room} link set lo up")
    for room, own, at_router, there in (("home", HOME, INSIDE, "inside"), ("away", AWAY, OUTSIDE, "outside")):
        run(f"ip link add eth0 netns {room} type veth peer name {there} netns router")
        run(f"ip -n {room} addr add {own}/24 brd + dev eth0")
        run(f"ip -n router addr add {at_router}/24 brd + dev {there}")
        run(f"ip -n {room} link set eth0 up")
        run(f"ip -n router link set {there} up")
    run(f"ip -n home route add default via {INSIDE}")
    run("ip netns exec router sysctl -qw net.ipv4.ip_forward=1")
    rules = """table ip nat {
        chain in { type nat hook prerouting priority -100; }
        chain out { type nat hook postrouting priority 100; oifname "outside" masquerade; }
    }
    table ip wall { chain through { type filter hook forward priority 0; policy drop; ct state established,related accept; iifname "inside" accept; ct status dnat accept; }
    }"""
    subprocess.run(["ip", "netns", "exec", "router", "nft", "-f", "-"], input=rules, text=True, check=True)


class Doors:
    """The router's own list: outside door -> (inside door, for how long)."""
    def __init__(self):
        self.open = {}

    def write(self):
        rules = "flush chain ip nat in\n" + "".join(f'add rule ip nat in iifname "outside" tcp dport {o} dnat to {HOME}:{i}\n' for o, (i, _) in self.open.items())
        subprocess.run(["nft", "-f", "-"], input=rules, text=True, check=True)
        print("doors:", ", ".join(f"{o} to {i} for {s} s" for o, (i, s) in sorted(self.open.items())) or "none", flush=True)

    def set(self, outside, inside, seconds):
        self.open[outside] = (inside, seconds)
        self.write()

    def close(self, outside=None, inside=None):
        self.open = {o: v for o, v in self.open.items() if o != outside and v[0] != inside}
        self.write()


def answer_pmp(question, doors):
    if question == b"\0\0":
        return struct.pack(">BBHI4s", 0, 128, 0, 1, socket.inet_aton(OUTSIDE))
    if len(question) != 12 or question[1] != 2:
        return None
    _, _, _, inside, outside, seconds = struct.unpack(">BBHHHI", question)
    if seconds:
        doors.set(outside, inside, seconds)
    else:
        doors.close(inside=inside)
        outside = 0
    return struct.pack(">BBHIHHI", 0, 130, 0, 1, inside, outside, seconds)


PAGE = """<?xml version="1.0"?><root><device><serviceList><service><serviceType>urn:schemas-upnp-org:service:Layer3Forwarding:1</serviceType>
<controlURL>/no</controlURL></service></serviceList><deviceList><device><serviceList><service><serviceType>urn:schemas-upnp-org:service:WANIPConnection:1</serviceType>
<controlURL>/doors</controlURL></service></serviceList></device></deviceList></device></root>"""


def answer_web(request, doors):
    value = lambda name: re.search(rf"<{name}>(.*?)</{name}>", request)[1]
    if request.startswith("GET /home.xml "):
        return "200 OK", PAGE
    if "#GetExternalIPAddress" in request:
        return "200 OK", f"<NewExternalIPAddress>{OUTSIDE}</NewExternalIPAddress>"
    if "#AddPortMapping" in request:
        assert value("NewInternalClient") == HOME
        doors.set(int(value("NewExternalPort")), int(value("NewInternalPort")), int(value("NewLeaseDuration")))
        return "200 OK", "<done/>"
    if "#DeletePortMapping" in request:
        doors.close(outside=int(value("NewExternalPort")))
        return "200 OK", "<done/>"
    return "500 No", "<errorCode>401</errorCode>"


def serve(way):
    doors = Doors()
    asks = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    asks.bind((INSIDE, 5351) if way == "pmp" else ("", 1900))
    if way == "upnp":
        asks.setsockopt(socket.IPPROTO_IP, socket.IP_ADD_MEMBERSHIP, socket.inet_aton("239.255.255.250") + socket.inet_aton(INSIDE))
    web = socket.create_server((INSIDE, 5000))
    print("the router listens", flush=True)
    while True:
        for sock in select.select([asks, web], [], [])[0]:
            if sock is asks:
                question, sender = asks.recvfrom(2048)
                answer = answer_pmp(question, doors) if way == "pmp" else f"HTTP/1.1 200 OK\r\nLOCATION: http://{INSIDE}:5000/home.xml\r\n\r\n".encode()
                if answer:
                    asks.sendto(answer, sender)
                continue
            line, _ = web.accept()
            with line:
                line.settimeout(3)
                request = b""
                while b"\r\n\r\n" not in request or len(request.split(b"\r\n\r\n", 1)[1]) < int((re.search(rb"Content-Length: (\d+)", request) or [0, 0])[1]):
                    request += line.recv(4096)
                how, body = answer_web(request.decode(), doors)
                line.sendall(f"HTTP/1.0 {how}\r\n\r\n{body}".encode())


def main():
    what = sys.argv[1] if len(sys.argv) == 2 else ""
    if what == "up":
        up()
    elif what == "down":
        for room in ROOMS:
            run(f"ip netns del {room}", must=False)
    elif what in ("pmp", "upnp"):
        serve(what)
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
