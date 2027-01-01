"""A small server that speaks the Japanese way, for File 1 or File 2, for tests: login page, lobby and match on this computer only. It keeps nothing. Everybody comes in
whose password is his ID backwards.

What it asks of a player, and in which order, was read in the code of a server that consoles play on, and in the game's own program: not in our client."""
import hashlib
import selectors
import socket
import ssl
import struct
import subprocess
import sys
import time
import urllib.parse
from pathlib import Path

SEED = 0x2837
KEY = b"LOCKROCK"
ASKS, ANSWERS, TELLS = 1, 2, 16
LOGIN_NAME = "www01.kddi-mmbb.jp"        # what the consoles look up
AREAS, ROOMS = 10, 30
TALKS_EVERY = 5                          # seconds; a real one: 30 and 60
LONGEST_WAITING = 1 << 20


def make_certificates(folder):
    """A certificate for the login page, vouched for by one of our own that is made here too. Answers (the page's, that one)."""
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    run = lambda *words: subprocess.run(["openssl", *map(str, words)], check=True, capture_output=True)
    (folder / "names.txt").write_text("subjectAltName=DNS:www01.kddi-mmbb.jp\nextendedKeyUsage=serverAuth\nbasicConstraints=CA:FALSE\n")
    run("req", "-x509", "-newkey", "rsa:2048", "-nodes", "-sha256", "-days", 30, "-subj", "/CN=Test", "-keyout", folder / "ours.key", "-out", folder / "ours.pem")
    run("x509", "-in", folder / "ours.pem", "-outform", "der", "-out", folder / "ours.der")
    run("req", "-newkey", "rsa:2048", "-nodes", "-subj", "/CN=www01.kddi-mmbb.jp", "-keyout", folder / "page.key", "-out", folder / "page.csr")
    run("x509", "-req", "-sha256", "-in", folder / "page.csr", "-CA", folder / "ours.pem", "-CAkey", folder / "ours.key", "-CAcreateserial", "-days", 30,
        "-extfile", folder / "names.txt", "-out", folder / "page.pem")
    return folder / "page.pem", folder / "ours.der"


def make_own_certificate(folder, name):
    """One like many fan servers have: made by itself, out of date, and for another name. Answers the file; its key lies beside it."""
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    subprocess.run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-sha256", "-not_before", "20200101000000Z", "-not_after", "20210101000000Z", "-subj",
                    "/CN=fan.example", "-keyout", str(folder / f"{name}.key"), "-out", str(folder / f"{name}.pem")], check=True, capture_output=True)
    return folder / f"{name}.pem"


def key_print(certificate):
    """The SHA-256 of a certificate's public key, as 64 letters."""
    key = subprocess.run(["openssl", "x509", "-in", str(certificate), "-noout", "-pubkey"], check=True, capture_output=True).stdout
    return hashlib.sha256(ssl.PEM_cert_to_DER_cert(key.decode().replace("PUBLIC KEY", "CERTIFICATE"))).hexdigest().upper()


def where_is(question, names):
    """A name server's answer to a question for a name, from NAMES: an address, or another name. None for what is no question."""
    if len(question) < 17 or question[2] & 0x80 or question[4:6] != b"\0\1":
        return None
    parts, at = [], 12
    while question[at]:
        parts.append(question[at + 1:at + 1 + question[at]].decode("ascii").lower())
        at += 1 + question[at]
    asked, name, records = question[12:at + 5], ".".join(parts), []
    owner = b"\xC0\x0C"                                                 # "the name that stands at place 12", which is the one asked for
    while name in names:
        value = names[name]
        is_address = value.replace(".", "").isdigit()
        data = socket.inet_aton(value) if is_address else b"".join(bytes([len(p)]) + p.encode() for p in value.split(".")) + b"\0"
        records.append(owner + struct.pack(">HHIH", 1 if is_address else 5, 1, 60, len(data)) + data)
        owner, name = data, value
    return question[:2] + bytes([0x81, 0x80 if records else 0x83]) + struct.pack(">HHHH", 1, len(records), 0, 0) + asked + b"".join(records)


def words(text):
    raw = text if isinstance(text, bytes) else text.encode("ascii", "replace")
    return struct.pack(">H", len(raw)) + raw


def session_of(ten, number):
    """The eight digits of a login, from the ten that a message carries."""
    first, second = ((int(ten[i:i + 5]) - number) % 100000 for i in (0, 5))
    return f"{first:04d}{second:04d}"


class Message:
    """What one message from a player holds, read from its start."""
    def __init__(self, body, number, refused):
        self.body, self.number, self.refused, self.at = body, number, refused == 0xFF, 0

    def take(self, size):
        if self.at + size > len(self.body):
            raise ValueError("the message is too short")
        self.at += size
        return self.body[self.at - size:self.at]

    def value(self, size):
        return int.from_bytes(self.take(size), "big")

    def text(self):
        size, total = self.value(2) - 2, self.value(2)
        plain = bytes(b ^ KEY[i & 7] ^ (SEED + (self.number & 0xFF) + i & 0xFF) for i, b in enumerate(self.take(size)))
        if sum(plain) & 0x7FFF != total:
            raise ValueError("the text's sum is wrong")
        return plain


class Room:
    def __init__(self, area, slot):
        self.area, self.slot, self.name, self.password = area, slot, "", b""
        self.rules, self.property, self.members, self.playing = [3, 0, 1, 0, 0, 0], 0, [], False


class Player:
    def __init__(self, sock, server):
        self.sock, self.server, self.waiting, self.number = sock, server, b"", 0
        self.session = self.id = self.name = ""
        self.about, self.town, self.area, self.room, self.ready = bytes(0xD0), 0, 0, None, False
        self.next_property, self.asked_times = 0, set()

    def send(self, way, command, body=b"", number=None, refused=False):
        if number is None:
            self.number += 1
            number = self.number
        try:
            self.sock.sendall(struct.pack(">BBHHHB3s", 0x18, way, command, len(body), number & 0xFFFF, 0xFF if refused else 0, b"\xff" * 3) + body)
        except OSError:
            pass                                                         # he has gone; the next look at his line says so

    def record(self):
        return words(self.id) + words(self.name) + words(self.about)


class Server:
    def __init__(self, lobby_port=0, game_port=0, web_port=0, say=lambda text: None, certificate=None, game=1, names=None):
        self.say, self.wait, self.players, self.rooms = say, selectors.DefaultSelector(), {}, {}
        self.last_talk, self.seats, self.gamers, self.ids = time.monotonic(), {}, {}, 0                    # by session: (match, number); by socket: [session, bytes]
        self.safety = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        self.pages, self.behind = 0, {}
        self.is_first_file = game == 1
        self.safety.load_cert_chain(certificate, Path(certificate).with_suffix(".key"))
        # File 2 has ten towns, of which the first is closed here, and six areas in each; its login page is another
        self.file, self.towns, self.areas, self.folder = (game, *((2, AREAS, "00000002") if game == 1 else (10, 6, "00000010")))
        self.closed_town = 0 if game == 1 else 1
        self.results = []                                                # of matches, as the players told them
        self.sessions, self.browsers = {}, {}                            # who logged in; half a request of somebody who asks for a page
        self.lobby, self.game, self.web = (self.listen(port) for port in (lobby_port, game_port, web_port))
        self.web_port = self.web.getsockname()[1]
        # The name server that fan servers have: without NAMES it hears the questions and says nothing
        self.names, self.questions = names, []
        self.dns = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.dns.bind(("127.0.0.1", 0))
        self.wait.register(self.dns, selectors.EVENT_READ)
        self.dns_port = self.dns.getsockname()[1]
        self.lobby_port, self.game_port = self.lobby.getsockname()[1], self.game.getsockname()[1]

    def listen(self, port):
        sock = socket.create_server(("127.0.0.1", port))
        self.wait.register(sock, selectors.EVENT_READ)
        return sock

    def step(self, seconds=0.05):
        if time.monotonic() - self.last_talk > TALKS_EVERY:
            self.last_talk = time.monotonic()
            for player in self.players.values():
                if player.id:
                    player.send(TELLS, 0x6202, bytes.fromhex("0002000103e70001"))
                    player.send(ASKS, 0x6001)
        for key, _ in self.wait.select(seconds):
            sock = key.fileobj
            if sock in (self.lobby, self.game, self.web):
                self.come_in(sock)
            elif sock is self.dns:
                self.read_question()
            elif sock in self.players:
                self.read_player(self.players[sock])
            elif sock in self.gamers:
                self.read_gamer(sock)
            elif sock in self.browsers:
                self.read_browser(sock)

    def close(self):
        for key in list(self.wait.get_map().values()):
            key.fileobj.close()
        self.wait.close()

    def come_in(self, door):
        sock, _ = door.accept()
        if door is self.web:
            sock.settimeout(5)
            try:
                sock = self.safety.wrap_socket(sock, server_side=True)
            except OSError as fault:                                     # the other side does not trust us, or speaks in plain letters
                self.say(f"no safe line: {fault}")
                sock.close()
                return
        self.wait.register(sock, selectors.EVENT_READ)
        if door is self.lobby:
            self.players[sock] = Player(sock, self)
            self.players[sock].send(ASKS, 0x6101, struct.pack(">H", SEED))
        elif door is self.web:
            self.browsers[sock] = b""
        else:
            self.gamers[sock] = ["", b""]
            sock.sendall(bytes.fromhex("280110310000000100ffffff"))

    def read_question(self):
        question, sender = self.dns.recvfrom(512)
        self.questions.append((sender[1], question[:2]))
        answer = where_is(question, self.names) if self.names else None
        if answer:
            self.dns.sendto(answer, sender)

    # ---- The login page ----

    def read_browser(self, sock):
        try:
            new = sock.recv(65536)
            while sock.pending():
                new += sock.recv(65536)
        except OSError:
            new = b""
        self.browsers[sock] += new
        head, _, body = self.browsers[sock].partition(b"\r\n\r\n")
        length = next((int(line.split(b":")[1]) for line in head.split(b"\r\n") if line.lower().startswith(b"content-length:")), 0)
        if new and (b"\r\n\r\n" not in self.browsers[sock] or len(body) < length):
            return
        if new:
            path, form = head.split(b" ")[1].decode(), dict(urllib.parse.parse_qsl(body.decode()))
            cookie = next((line.split(b":", 1)[1].strip().decode() for line in head.split(b"\r\n") if line.lower().startswith(b"cookie:")), "")
            status, more = "200 OK", ""
            page = self.page(path, form)
            if not self.is_first_file and path.endswith("CRS-login.jsp"):       # as OBSRV: the login only answers where to go, and wants its cookie back there
                self.behind[f"visit={len(self.behind)}"] = page
                status = "302 Found"
                more = f"Location: {'start' if 'game-start' in page else 'enter'}.jsp?a=1&b=2\r\nSet-Cookie: old=1; path=/\r\nSet-Cookie: visit={len(self.behind) - 1}; path=/; secure\r\n"
                page = "<html><body>Moved</body></html>"
            elif path.endswith("start.jsp?a=1&b=2"):                       # who is signed in now, and a button to go on with
                page = ('<html><body>Signed in as you<a href="enter.jsp">Other user</a><form method=post action="go.jsp"><input type=hidden name=go value=1>'
                        '<input type=submit name=auto value="LOGIN"></form></body></html>')
            elif path.endswith("go.jsp"):
                known = form.get("go") == "1" and form.get("auto") == "LOGIN"
                page = self.behind.get(cookie.replace("old=1; ", ""), "") if known else "<html><head><!--CRS-error--></head></html>"
            page = page.encode()
            self.pages += 1
            stays = self.pages % 2 == 0                      # a real server may say how long its page is and leave the line open
            length = b"Content-Length: %d\r\n" % len(page) if stays else b""
            sock.sendall(f"HTTP/1.0 {status}\r\n{more}Content-Type: text/html\r\n".encode() + length + b"\r\n" + page)
            if stays:
                self.browsers[sock] = b""
                return
        self.wait.unregister(sock)
        try:
            sock.unwrap()
        except OSError:
            pass
        sock.close()
        del self.browsers[sock]

    def page(self, path, form):
        place = f"http://www01.kddi-mmbb.jp/{self.folder}/"
        if not path.startswith(f"/{self.folder}/"):
            return "<html><head><!--CRS-error--></head></html>"
        if path.endswith("CRS-top.jsp"):
            # As real servers may: the first page only sends its reader on, by itself or with a link
            return ("<HTML><HEAD><!--CRS-top--><META HTTP-EQUIV=Refresh CONTENT='0; URL=enter.jsp'></HEAD></HTML>" if self.is_first_file else
                    f'<html><!-- <a href="wrong.jsp"> --><body><a href="#top">.</a><a class=go href="{place}enter.jsp?a=1&amp;b=2">LOGIN</a></body></html>')
        if path.endswith("enter.jsp") or path.endswith("enter.jsp?a=1&b=2"):
            return (f'<html><form method="post" action="{place}CRS-login.jsp"><!--INPUT-ID--><input type="text" name="username">'
                    '<!--INPUT-PWD--><input type="password" name="password"><input type=hidden name=sent value="a b"></form></html>' if self.is_first_file else
                    '<html><form action=wrong.jsp><input type=submit name=auto value="Auto login"></form><FORM METHOD=POST ACTION=CRS-login.jsp><INPUT TYPE=HIDDEN NAME=sent VALUE="a b">'
                    '<INPUT NAME=username SIZE=14><INPUT TYPE=PASSWORD NAME=password><INPUT TYPE=SUBMIT NAME=login VALUE="LOGIN"></FORM></html>')
        if path.endswith("CRS-login.jsp"):
            if form.get("sent") != "a b" or (not self.is_first_file and form.get("login") != "LOGIN") or not form.get("username") or form.get("password") != form["username"][::-1]:
                return "<html><head><!--CRS-error--></head></html>"
            session = f"{12340000 + len(self.sessions):08d}"
            self.sessions[session] = form["username"]
            return f'<html><head><!--CRS-game-start--></head><!--<CSV>\n"OK",\n"{session}",\n"{place}CRS-lbs-info-get.jsp",\n"{place}CRS-game-end.jsp",\n</CSV>--></html>'
        if path.endswith("CRS-lbs-info-get.jsp") and form.get("connection-id") in self.sessions:
            return f'<html><head><!--CRS-lbs-info-get--></head><!--<CSV>\n"OK",\n"127.0.0.1:{self.lobby_port}",\n"0",\n"100",\n"000000000001,EAST TOWN,1",\n"<BODY>Scenario<END>",\n" ",\n"127.0.0.1:{self.lobby_port}",\n"0",\n"100",\n"000000000001,WEST TOWN,2",\n"<BODY>Free<END>",\n" ",\n</CSV>--></html>'
        return "<html><head><!--CRS-error--></head></html>"

    # ---- The match: what one says goes to the others ----

    def read_gamer(self, sock):
        gamer = self.gamers[sock]
        try:
            new = sock.recv(65536)
        except OSError:
            new = b""
        gamer[1] += new
        if not gamer[0] and len(gamer[1]) >= 22:
            if gamer[1][:6] != bytes.fromhex("82021031000a") or gamer[1][6:8] != b"\0\1":
                self.say(f"a player is put out of the match: he answers {gamer[1][:12].hex()}")
                new = b""
            gamer[0] = session_of(gamer[1][12:22].decode("ascii"), int.from_bytes(gamer[1][6:8], "big"))
            gamer[1] = gamer[1][22:]
            self.say(f"somebody is in the match: {gamer[0] in self.seats}")
        if not new or (gamer[0] and gamer[0] not in self.seats) or len(gamer[1]) > LONGEST_WAITING:
            self.wait.unregister(sock)
            sock.close()
            del self.gamers[sock]
            return
        if gamer[0] and gamer[1] and not 2 <= gamer[1][0] <= 205:
            self.say(f"a packet of a wrong length: {gamer[1][0]}")
            gamer[1] = b""
        while gamer[0] and len(gamer[1]) >= 2 and len(gamer[1]) >= gamer[1][0] >= 2:
            packet, gamer[1] = gamer[1][:gamer[1][0]], gamer[1][gamer[1][0]:]
            for other, (session, _) in list(self.gamers.items()):
                if other is not sock and session and self.seats.get(session, (None,))[0] == self.seats[gamer[0]][0]:
                    try:
                        other.sendall(packet)
                    except OSError:
                        pass

    # ---- The lobby ----

    def read_player(self, player):
        try:
            new = player.sock.recv(65536)
            player.waiting += new
            while len(player.waiting) >= 12:
                who, way, command, size, number, refused = struct.unpack(">BBHHHB", player.waiting[:9])
                if who != 0x81 or size > 4096:
                    raise ValueError("this is no player's message")
                if len(player.waiting) < 12 + size:
                    break
                body, player.waiting = player.waiting[12:12 + size], player.waiting[12 + size:]
                self.hear(player, way, command, number, Message(body, number, refused))
        except ConnectionError:                                          # his program has ended, which is no fault of his
            new = b""
        except (OSError, ValueError) as fault:
            self.say(f"a player is put out: {fault}")
            new = b""
        if not new:
            self.leave_room(player)
            self.wait.unregister(player.sock)
            player.sock.close()
            del self.players[player.sock]

    def room(self, player, slot):
        return self.rooms.get((player.town, player.area, slot))

    def tell_room(self, room, command, body=b"", but=None):
        for member in room.members:
            if member is not but:
                member.send(TELLS, command, body)

    def leave_room(self, player):
        room, player.room, player.ready = player.room, None, False
        if not room or room.playing or player not in room.members:
            return
        if room.members[0] is player:                                    # the host's room goes with him
            self.tell_room(room, 0x6505, words("<BODY>The host has gone.<END>"), player)
            for member in room.members:
                member.room = None
            del self.rooms[(*room.area, room.slot)]
        else:
            room.members.remove(player)
            self.tell_room(room, 0x6502, words(player.id))

    def result(self, player, message):
        """What a player tells of the match he played last."""
        if message.value(2) != (0x3456 if self.file == 1 else 0x4567) or message.text() != b"000000000000001":
            raise ValueError("the result is of no match that we know")
        if message.take(2) != (b"\0\0" if self.file == 1 else b"\x5A\x3C"):
            raise ValueError("the result has not the two bytes of the match's rules")
        told = dict(zip(("there", "cleared", "town", "scenario", "character"), message.take(5)), name=player.name, time=message.value(4), points=message.value(4), partners=[])
        for _ in range(3):
            came, character = message.take(2)
            told["partners"].append((came, character, message.text().rstrip(b"\0").decode(), message.text().decode()))
        message.take(16)
        if message.at != len(message.body) or told["there"] != 1:
            raise ValueError("the result has a wrong form")
        return told

    def hear(self, player, way, command, number, message):
        self.say(f"{player.name or '?'}: {command:04X} {len(message.body)}")
        answer = lambda body=b"", refused=False: player.send(ANSWERS, command, body, number, refused)
        room = player.room
        if way == ANSWERS:
            if command == 0x6101:
                if message.value(2) != 10:
                    raise ValueError("the session has a wrong length")
                player.session = session_of(message.take(10).decode("ascii"), number)
                message.text()
                if player.session not in self.sessions:
                    raise ValueError("he has not logged in")
                player.send(ASKS, 0x6103)
            elif command == 0x6103:
                message.take(3), message.text(), message.take(16)
                if len(message.body) != 33:
                    raise ValueError("the version has a wrong length")
                if self.file == 2 and 0x61A0 not in player.asked_times:
                    raise ValueError("he has not asked for the first times")
                player.send(TELLS, 0x6131, b"\0")
            elif command == 0x6138 and not message.refused:
                self.results.append(self.result(player, message))
        elif command == 0x6132:
            message.text()
            player.name, self.ids = message.text().decode("ascii"), self.ids + 1
            player.id = f"P{self.ids:05d}"
            answer(words(player.id))
            if player.session in self.seats:                             # he has played before
                player.send(ASKS, 0x6138)
            player.send(TELLS, 0x6104)
        elif command == 0x6190:
            player.about = message.text()
            if len(player.about) != 0xD0:
                raise ValueError("the player's record has a wrong size")
            answer()
        elif command in (0x61A0, 0x61A1) and self.file == 2:
            if len(message.body) != (command == 0x61A0):
                raise ValueError("the question for the times has a wrong length")
            player.asked_times.add(command)
            answer(struct.pack(">II", *((0x9012C, 600) if command == 0x61A0 else (900, 1800))))
        elif command == 0x6203:
            answer(struct.pack(">H", self.towns))
        elif command in (0x6206, 0x6304):
            place = message.value(2)
            answer(struct.pack(">HB", place, 1 if command == 0x6206 and place == self.closed_town else 3))
        elif command == 0x6205:
            town = message.value(2)
            answer(struct.pack(">5H", town, sum(p.town == town for p in self.players.values()), 0, 0xFFFF, 0))
        elif command == 0x6207:
            player.town, player.area = message.value(2), 0
            answer(struct.pack(">H", player.town), refused=player.town == self.closed_town)
        elif command == 0x6301:
            answer(struct.pack(">H", self.areas))
        elif command == 0x6303:
            area = message.value(2)
            answer(struct.pack(">5H", area, sum((p.town, p.area) == (player.town, area) for p in self.players.values()), 0, 0xFFFF, 0))
        elif command == 0x6305:
            player.area = message.value(2)
            answer(struct.pack(">H", player.area))
        elif command == 0x6401:
            answer(struct.pack(">H", ROOMS))
        elif 0x6402 <= command <= 0x6405 or command == 0x650A:
            slot = message.value(2)
            its = self.room(player, slot)
            there = len(its.members) if its else 0
            places = its.rules[0] + 1 if its else 4
            answer(struct.pack(">H", slot) + {
                0x6402: lambda: words(its.name if its else "(free)"),
                0x6403: lambda: struct.pack(">4H", there, 0, places, there),
                0x6404: lambda: bytes([1 if not its else 4 if its.playing or there >= places else 3]),
                0x6405: lambda: bytes([bool(its and its.password)]),
                0x650A: lambda: struct.pack(">I", its.property if its else 0)}[command]())
        elif command == 0x6606:
            its, rule = self.room(player, message.value(2)), message.value(1)
            answer(bytes([rule, its.rules[rule] if its else 0]))
        elif command == 0x6407:
            slot = message.value(2)
            if self.room(player, slot) or room:
                answer(words("<BODY>In use.<END>"), refused=True)
                return
            player.room = self.rooms[(player.town, player.area, slot)] = Room((player.town, player.area), slot)
            player.room.property = player.next_property
            player.room.members.append(player)
            answer(struct.pack(">H", slot))
        elif command == 0x6406:
            its, password = self.room(player, message.value(2)), message.text()
            if not its or its.password != password or len(its.members) > its.rules[0] or its.playing:
                answer(words("<BODY>Not possible.<END>"), refused=True)
                return
            self.tell_room(its, 0x6503, player.record())
            its.members.append(player)
            player.room = its
            answer(struct.pack(">H", its.slot))
        elif command == 0x640A:
            slot, members = message.value(2), room.members if room else []
            answer(struct.pack(">HBB", slot, 3, len(members)) + b"".join(m.record() for m in members))
        elif command == 0x6413:
            entries = bytes([len(room.members) if room else 0]) + b"".join(words(m.id) + bytes([m.ready]) for m in (room.members if room else []))
            answer(words(entries))
        elif command == 0x6609 and room:
            room.name = message.text().decode("ascii")
            answer()
        elif command == 0x660A and room:
            room.password = message.text()
            answer()
        elif command == 0x660B and room:
            rule = message.value(1)
            room.rules[rule] = message.value(1)
            answer(b"\1")
        elif command == 0x660C:
            answer()
        elif command == 0x6509 and (room or self.file == 2):             # File 2 says it before it makes the room
            wanted = message.value(4)
            if wanted & 0xF0000 not in (0x10000, 0x20000) or (self.file == 2 and not 1 <= wanted & 0xFF <= 11) or (self.file == 1 and wanted & 0xFF > 4):
                raise ValueError(f"no such scenario: {wanted:X}")
            if room:
                room.property = wanted
            player.next_property = wanted
            answer(struct.pack(">HI", room.slot if room else 0, wanted))
        elif command == 0x6504 and room:
            player.ready = message.value(1) != 0
            answer(bytes([player.ready]))
            self.tell_room(room, 0x6506, struct.pack(">HH", sum(m.ready for m in room.members), 0))
        elif command == 0x6501:
            answer()
            self.leave_room(player)
        elif command == 0x6701 and room:
            self.tell_room(room, 0x6702, words(player.id) + words(player.name) + words(message.text()) + bytes(4))
        elif command == 0x6508 and room and room.members[0] is player and all(m.ready for m in room.members):
            room.playing = True
            for seat, member in enumerate(room.members):
                self.seats[member.session] = (room, seat)
            self.tell_room(room, 0x6910)
        elif command == 0x6911 and room:
            answer(bytes([len(room.members)]))
        elif command == 0x6912 and room:
            answer(bytes([room.members.index(player) + 1]))
        elif command == 0x6913 and room:
            seat = message.value(1)
            answer(bytes([seat, 1]) + room.members[seat - 1].record() + b"\0\0\6")
        elif command == 0x6917:
            answer(bytes([message.value(1)]) + bytes(22))
        elif command == 0x6915:
            answer(words("000000000000001") + b"\0\0")
        elif command == 0x6914 and room:
            answer(words(bytes([1, room.rules[2], room.rules[3]]) + bytes(13) if self.file == 1 else bytes([1, room.rules[2], room.rules[3]]) + bytes(11) + b"\x5A\x3C" + bytes(16)))
        elif command == 0x6916:
            answer(struct.pack(">H4sHHI", 4, socket.inet_aton("127.0.0.1"), 2, self.game_port, 0x1E00))
        elif command == 0x6002:
            answer()
            player.town = player.area = 0
        elif command not in (0x6141, 0x6508):
            raise ValueError(f"{command:04X} is not known here, or not now")


def main():
    page, ours = make_certificates(sys.argv[1])
    print(f"start the program with --test-certificate {ours}")
    server = Server(*(int(port) for port in sys.argv[2:5]), certificate=page, say=lambda text: print(text, flush=True))
    print(f"login {server.web_port}, lobby {server.lobby_port}, match {server.game_port}; Ctrl+C ends it", flush=True)
    try:
        while True:
            server.step(1)
    except KeyboardInterrupt:
        server.close()


if __name__ == "__main__":
    main()
