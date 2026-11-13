#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""A tiny FTP server for trying RayoCommander's "Copiar desde/hacia servidor" without internet.

Only the standard library is used. It listens on 127.0.0.1 ONLY (nothing outside this PC can reach it) and
confines every client to one folder.

    python scripts/test_ftp_server.py                 # serves a temporary folder with a few sample files
    python scripts/test_ftp_server.py D:/some/folder  # serves that folder (uploads are written there)

In RayoCommander (Ctrl+Shift+F): protocol FTP, server 127.0.0.1, port 2121, user "test", password "test1234".
Press Ctrl+C to stop.
"""
import os
import socket
import socketserver
import sys
import tempfile
import threading
import time

HOST, PORT = "127.0.0.1", 2121
USER, PASSWORD = "test", "test1234"


class Session(socketserver.StreamRequestHandler):
    def setup(self):
        super().setup()
        self.root = self.server.root
        self.cwd = "/"
        self.authed = False
        self.user_ok = False
        self.pasv = None
        self.rest = 0

    # ---- helpers
    def reply(self, text):
        self.wfile.write((text + "\r\n").encode("utf-8"))
        self.wfile.flush()

    def real(self, path):
        """Maps a client path to a real one, never outside the root."""
        if not path.startswith("/"):
            path = self.cwd.rstrip("/") + "/" + path
        parts = []
        for piece in path.split("/"):
            if piece in ("", "."):
                continue
            if piece == "..":
                if parts:
                    parts.pop()
                continue
            parts.append(piece)
        virtual = "/" + "/".join(parts)
        real = os.path.normpath(os.path.join(self.root, *parts))
        if os.path.commonpath([real, self.root]) != self.root:
            return None, "/"
        return real, virtual

    def open_data(self):
        if not self.pasv:
            self.reply("425 Use PASV or EPSV first.")
            return None
        listener = self.pasv
        self.pasv = None
        listener.settimeout(15)
        try:
            conn, _ = listener.accept()
        except OSError:
            self.reply("425 Can't open data connection.")
            return None
        finally:
            listener.close()
        return conn

    def start_pasv(self):
        listener = socket.socket()
        listener.bind((HOST, 0))
        listener.listen(1)
        self.pasv = listener
        return listener.getsockname()[1]

    # ---- main loop
    def handle(self):
        self.reply("220 RayoCommander test server (local only)")
        while True:
            line = self.rfile.readline()
            if not line:
                return
            text = line.decode("utf-8", "replace").rstrip("\r\n")
            cmd, _, arg = text.partition(" ")
            cmd = cmd.upper()
            try:
                if not self.dispatch(cmd, arg):
                    return
            except Exception as error:  # a broken command must never kill the server
                self.reply("451 Internal error: %s" % error)

    def dispatch(self, cmd, arg):
        if cmd == "USER":
            self.user_ok = arg in (USER, "anonymous", "ftp")
            self.anonymous = arg in ("anonymous", "ftp")
            self.reply("331 Password required")
        elif cmd == "PASS":
            if self.user_ok and (self.anonymous or arg == PASSWORD):
                self.authed = True
                self.reply("230 Logged in")
            else:
                self.reply("530 Login incorrect")
        elif cmd == "QUIT":
            self.reply("221 Bye")
            return False
        elif cmd in ("SYST",):
            self.reply("215 UNIX Type: L8")
        elif cmd == "FEAT":
            self.wfile.write(b"211-Features:\r\n EPSV\r\n SIZE\r\n MDTM\r\n UTF8\r\n211 End\r\n")
        elif cmd in ("OPTS", "NOOP", "MODE", "STRU", "ALLO"):
            self.reply("200 OK")
        elif not self.authed:
            self.reply("530 Please log in first")
        elif cmd == "PWD" or cmd == "XPWD":
            self.reply('257 "%s"' % self.cwd)
        elif cmd == "CWD" or cmd == "XCWD":
            real, virtual = self.real(arg)
            if real and os.path.isdir(real):
                self.cwd = virtual
                self.reply("250 OK")
            else:
                self.reply("550 No such directory")
        elif cmd == "CDUP":
            _, virtual = self.real("..")
            self.cwd = virtual
            self.reply("250 OK")
        elif cmd == "TYPE":
            self.reply("200 Type set")
        elif cmd == "PASV":
            port = self.start_pasv()
            self.reply("227 Entering Passive Mode (127,0,0,1,%d,%d)" % (port // 256, port % 256))
        elif cmd == "EPSV":
            port = self.start_pasv()
            self.reply("229 Entering Extended Passive Mode (|||%d|)" % port)
        elif cmd in ("LIST", "NLST"):
            self.send_listing(arg, names_only=(cmd == "NLST"))
        elif cmd == "RETR":
            self.send_file(arg)
        elif cmd == "STOR":
            self.receive_file(arg)
        elif cmd == "SIZE":
            real, _ = self.real(arg)
            if real and os.path.isfile(real):
                self.reply("213 %d" % os.path.getsize(real))
            else:
                self.reply("550 No such file")
        elif cmd == "MDTM":
            real, _ = self.real(arg)
            if real and os.path.exists(real):
                self.reply("213 " + time.strftime("%Y%m%d%H%M%S", time.gmtime(os.path.getmtime(real))))
            else:
                self.reply("550 No such file")
        elif cmd == "MKD" or cmd == "XMKD":
            real, virtual = self.real(arg)
            if real:
                os.makedirs(real, exist_ok=True)
                self.reply('257 "%s" created' % virtual)
            else:
                self.reply("550 Not allowed")
        elif cmd == "REST":
            self.rest = int(arg or 0)
            self.reply("350 Restarting")
        else:
            self.reply("502 Command not implemented")
        return True

    def send_listing(self, arg, names_only):
        target = arg if arg and not arg.startswith("-") else ""
        real, _ = self.real(target or ".")
        if not real or not os.path.isdir(real):
            self.reply("550 No such directory")
            return
        self.reply("150 Here comes the listing")
        conn = self.open_data()
        if not conn:
            return
        lines = []
        for name in sorted(os.listdir(real)):
            full = os.path.join(real, name)
            if names_only:
                lines.append(name)
                continue
            stat = os.stat(full)
            kind = "d" if os.path.isdir(full) else "-"
            when = time.strftime("%b %d %H:%M", time.localtime(stat.st_mtime))
            lines.append("%srw-r--r-- 1 test test %12d %s %s" % (kind, stat.st_size, when, name))
        conn.sendall(("\r\n".join(lines) + ("\r\n" if lines else "")).encode("utf-8"))
        conn.close()
        self.reply("226 Done")

    def send_file(self, arg):
        real, _ = self.real(arg)
        if not real or not os.path.isfile(real):
            self.reply("550 No such file")
            return
        self.reply("150 Sending")
        conn = self.open_data()
        if not conn:
            return
        with open(real, "rb") as f:
            f.seek(self.rest)
            self.rest = 0
            while True:
                chunk = f.read(65536)
                if not chunk:
                    break
                conn.sendall(chunk)
        conn.close()
        self.reply("226 Done")

    def receive_file(self, arg):
        real, _ = self.real(arg)
        if not real or os.path.isdir(real):
            self.reply("550 Not allowed")
            return
        os.makedirs(os.path.dirname(real), exist_ok=True)
        self.reply("150 Ready to receive")
        conn = self.open_data()
        if not conn:
            return
        with open(real, "wb") as f:
            while True:
                chunk = conn.recv(65536)
                if not chunk:
                    break
                f.write(chunk)
        conn.close()
        self.reply("226 Done")


class Server(socketserver.ThreadingTCPServer):
    allow_reuse_address = True
    daemon_threads = True


def main():
    if len(sys.argv) > 1:
        root = os.path.abspath(sys.argv[1])
        os.makedirs(root, exist_ok=True)
    else:
        root = tempfile.mkdtemp(prefix="rc_ftp_")
        with open(os.path.join(root, "readme.txt"), "w", encoding="utf-8") as f:
            f.write("Hello from the RayoCommander test FTP server.\n")
        with open(os.path.join(root, "sample-1MB.bin"), "wb") as f:
            f.write(os.urandom(1024 * 1024))
        os.makedirs(os.path.join(root, "carpeta"), exist_ok=True)
        with open(os.path.join(root, "carpeta", "dentro.txt"), "w", encoding="utf-8") as f:
            f.write("Un archivo dentro de una carpeta.\n")
    server = Server((HOST, PORT), Session)
    server.root = os.path.realpath(root)
    print("Servidor FTP de prueba (solo este equipo)")
    print("  Carpeta servida : %s" % server.root)
    print("  Direccion       : 127.0.0.1  puerto %d" % PORT)
    print("  Usuario / clave : %s / %s   (tambien anonimo)" % (USER, PASSWORD))
    print("Ctrl+C para detener.")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nDetenido.")


if __name__ == "__main__":
    main()
