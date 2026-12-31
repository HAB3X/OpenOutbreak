"""A small releases page on this computer, for tests of the launcher's updates: it answers as GitHub does, over https, with a certificate made here. A launcher built with
LAUNCHER_TEST_UPDATES asks it in place of every server.

    python3 -I tools/stand_in_releases.py FOLDER PORT [FAULT]      FOLDER holds the made-up release's files; the certificate goes to FOLDER/certificate

FAULT: wrong-sum, broken-off, silent, nonsense, other-name (a certificate for somebody else) or no-file. It ends when its input does. Its first line of output is what goes into OPENOUTBREAK_TEST_UPDATES.
"""
import hashlib
import http.server
import json
import os
import re
import ssl
import subprocess
import sys
import threading
import time
from pathlib import Path

NAMES = "DNS:api.github.com,DNS:github.com,DNS:release-assets.githubusercontent.com"
NOTES = "## New\n\n- **Eight characters** in every scenario\n- Faster start\n- [Rooms](https://example.com) keep their password\n\n<b>Thanks</b> to everybody who wrote."


def make_certificate(folder, names):
    folder.mkdir(exist_ok=True)

    def openssl(*words):
        subprocess.run(["openssl", *map(str, words)], check=True, capture_output=True)
    (folder / "names.txt").write_text(f"subjectAltName={names}\nextendedKeyUsage=serverAuth\nbasicConstraints=CA:FALSE\n")
    openssl("req", "-x509", "-newkey", "rsa:2048", "-nodes", "-sha256", "-days", 30, "-subj", "/CN=Test", "-keyout", folder / "ours.key", "-out", folder / "ours.pem")
    openssl("x509", "-in", folder / "ours.pem", "-outform", "der", "-out", folder / "ours.der")
    openssl("req", "-newkey", "rsa:2048", "-nodes", "-subj", "/CN=stand-in", "-keyout", folder / "page.key", "-out", folder / "page.csr")
    openssl("x509", "-req", "-sha256", "-in", folder / "page.csr", "-CA", folder / "ours.pem", "-CAkey", folder / "ours.key", "-CAcreateserial", "-days", 30, "-extfile",
            folder / "names.txt", "-out", folder / "page.pem")


class Page(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    files, fault = {}, ""

    def log_message(self, form, *words):
        print("asked:", self.headers.get("Host"), self.path.split("?")[0], "|", self.headers.get("User-Agent"), flush=True)

    def in_pieces(self, body):
        self.send_response(200)
        self.send_header("Transfer-Encoding", "chunked")
        self.end_headers()
        for at in range(0, len(body), 700):
            piece = body[at:at + 700]
            self.wfile.write(b"%x\r\n%s\r\n" % (len(piece), piece))
        self.wfile.write(b"0\r\n\r\n")

    def do_GET(self):
        self.close_connection = True
        host, name = self.headers.get("Host"), self.path.rsplit("/", 1)[-1]
        if self.fault == "silent":
            time.sleep(60)
        elif host == "api.github.com":
            versions = sorted({re.match(r"OpenOutbreak-([\d.]+(?:-[a-z]+\d*)?)-", file)[1] for file in self.files if file.startswith("OpenOutbreak-")})
            releases = [{"tag_name": f"v{version}", "draft": False, "prerelease": "-" in version, "body": NOTES,
                         "assets": [] if self.fault == "no-file" else [{"name": file, "size": path.stat().st_size} for file, path in self.files.items() if f"-{version}-" in file]}
                        for version in versions]
            self.in_pieces(b"<html>[" if self.fault == "nonsense" else json.dumps(releases).encode())
        elif host == "github.com" and name in self.files:
            self.send_response(302)
            self.send_header("Location", f"https://release-assets.githubusercontent.com/kept/{name}?a=1&b=%2F")
            self.send_header("Content-Length", "0")
            self.end_headers()
        elif host.endswith("githubusercontent.com") and name.split("?")[0] in self.files:
            body = self.files[name.split("?")[0]].read_bytes()
            self.send_response(200)
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body[:len(body) // 2] if self.fault == "broken-off" and not name.startswith("SHA") else body)
        else:
            self.send_error(404)


def main():
    folder, port, fault = Path(sys.argv[1]).resolve(), int(sys.argv[2]), (sys.argv[3:] or [""])[0]
    sums = "".join(f"{hashlib.sha256(file.read_bytes()).hexdigest()}  {file.name}\n" for file in sorted(folder.glob("OpenOutbreak-*")))
    if fault == "wrong-sum":
        sums = re.sub(r"^.", lambda m: "0" if m[0] != "0" else "1", sums, flags=re.M)
    certificate = folder / "certificate"
    make_certificate(certificate, "DNS:other.example" if fault == "other-name" else NAMES)
    (certificate / "SHA256SUMS.txt").write_text(sums)
    Page.files, Page.fault = {file.name: file for file in [*folder.glob("OpenOutbreak-*"), certificate / "SHA256SUMS.txt"]}, fault
    server = http.server.ThreadingHTTPServer(("127.0.0.1", port), Page)
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(certificate / "page.pem", certificate / "page.key")
    server.socket = context.wrap_socket(server.socket, server_side=True)
    print(f"{server.server_address[1]} {certificate / 'ours.der'}", flush=True)
    threading.Thread(target=lambda: (sys.stdin.read(), os._exit(0)), daemon=True).start()
    server.serve_forever()


if __name__ == "__main__":
    main()
