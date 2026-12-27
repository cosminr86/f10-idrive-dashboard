# SPDX-License-Identifier: GPL-3.0-only
"""Run installer/dashboard.py against a fake head unit: a local SSH server whose shell works in a temporary folder.
Needs paramiko and a POSIX shell (Git Bash on Windows). No BMW files and no build are needed: the libraries and the
app's files are small stand-ins made here.

usage: python tests/test_installer.py
"""
import builtins
import contextlib
import hashlib
import io
import os
import re
import secrets
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import threading
from pathlib import Path

import paramiko

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "installer"))
import dashboard as m

GIT_BASH = r"C:\Program Files\Git\usr\bin\bash.exe"
SH = GIT_BASH if os.name == "nt" else shutil.which("sh")
PASSWORD = secrets.token_hex(8)
KEY = paramiko.RSAKey.generate(2048)
root = Path(tempfile.mkdtemp(prefix="fake-nbt-"))
fault = {"drop_on": None, "corrupt": None}
issued = []


def elf(*symbols):
    """a minimal ELF32 file that exports these symbols, enough for dashboard.exports()"""
    names, offsets = b"\0", []
    for symbol in symbols:
        offsets.append(len(names))
        names += symbol.encode() + b"\0"
    count = len(symbols) + 1
    start = 52 + 2 * 32
    hashes = struct.pack("<%dI" % (3 + count), 1, count, 0, *([0] * count))
    table = b"\0" * 16 + b"".join(struct.pack("<3I2BH", at, 0x1000, 4, 0x12, 0, 1) for at in offsets)
    hash_at, table_at = start, start + len(hashes)
    names_at = table_at + len(table)
    dynamic_at = names_at + len(names)
    dynamic = struct.pack("<8I", 4, hash_at, 5, names_at, 6, table_at, 0, 0)
    total = dynamic_at + len(dynamic)
    header = b"\x7fELF\1\1\1" + b"\0" * 9 + struct.pack("<2H5I6H", 3, 3, 1, 0, 52, 0, 0, 52, 32, 2, 0, 0, 0)
    loads = struct.pack("<8I", 1, 0, 0, 0, total, total, 5, 4096)
    dyn = struct.pack("<8I", 2, dynamic_at, dynamic_at, 0, len(dynamic), len(dynamic), 6, 4)
    return header + loads + dyn + hashes + table + names + dynamic


def posix(p):
    s = p.resolve().as_posix()
    return "/" + s[0].lower() + s[2:] if os.name == "nt" else s


def execute(channel, command, transport):
    data = b""
    while True:
        part = channel.recv(65536)
        if not part:
            break
        data += part
    if fault["drop_on"] and fault["drop_on"] in command:
        transport.close()
        return
    if fault["corrupt"] and command.startswith("cat > ") and fault["corrupt"] in command:
        data = data[:-1]
    issued.append(command)
    local = re.sub(r"(?<=[\s'\"])(/var/opt|/opt/hmi|/fs/ram3|/proc/boot|/boot/lib|/usr/lib|/lib)(?=[/\s'\"]|$)",
                   lambda hit: posix(root) + hit[1], command)
    r = subprocess.run([SH, "-c", "export PATH=/usr/bin:/bin:$PATH; " + local], input=data, capture_output=True)
    channel.sendall(r.stdout)
    channel.sendall_stderr(r.stderr)
    channel.send_exit_status(r.returncode)
    channel.shutdown_write()
    channel.close()


class Server(paramiko.ServerInterface):
    def __init__(self, transport):
        self.transport = transport

    def check_auth_password(self, user, password):
        return paramiko.AUTH_SUCCESSFUL if (user, password) == ("root", PASSWORD) else paramiko.AUTH_FAILED

    def get_allowed_auths(self, user):
        return "password"

    def check_channel_request(self, kind, chanid):
        return paramiko.OPEN_SUCCEEDED

    def check_channel_exec_request(self, channel, command):
        threading.Thread(target=execute, args=(channel, command.decode(), self.transport), daemon=True).start()
        return True


listener = socket.socket()
listener.bind(("127.0.0.1", 0))
listener.listen(20)
PORT = listener.getsockname()[1]


def serve():
    keep = []
    while True:
        conn, _ = listener.accept()
        t = paramiko.Transport(conn)
        t.add_server_key(KEY)
        keep.append(t)
        with contextlib.suppress(Exception):
            t.start_server(server=Server(t))


threading.Thread(target=serve, daemon=True).start()

# the fake car: two iDrive libraries, the reader's libraries, one other plugin
plugins = root / "var/opt/hmi/data/rw/Plugins"
home = plugins / "CarF10"
ram = root / "fs/ram3"
libs = root / "opt/hmi/lib"
for d in (plugins / "OtherPlugin", ram, libs, root / "lib", root / "proc/boot"):
    d.mkdir(parents=True)
APP_SYMBOLS = {"libAppFramework.A.so": ["app_one", "app_two"], "libCoreFramework.A.so": ["core_one"]}
for name, symbols in APP_SYMBOLS.items():
    (libs / name).write_bytes(elf(*symbols))
(root / "proc/boot/libc.so.3").write_bytes(elf("printf", "malloc"))
(root / "lib/libm.so.2").write_bytes(elf("sqrt"))
(root / "lib/libcpp.so.4").write_bytes(elf("operator_new"))
other = plugins / "OtherPlugin/OtherPlugin.manifest"
other.write_text("<plugin><id>224</id></plugin>")

# the stand-in build
m.PAYLOAD_DIR = root / "payload"
m.PAYLOAD_DIR.mkdir()
for name in m.FILES:
    (m.PAYLOAD_DIR / name).write_bytes(("stand-in for %s\n" % name).encode() * 40)
(m.PAYLOAD_DIR / "symbols.txt").write_text("".join(f"{lib} {s}\n" for lib, symbols in APP_SYMBOLS.items() for s in symbols))
m.SYMBOLS = root / "reader-symbols.txt"
m.SYMBOLS.write_text("printf\nsqrt\noperator_new\n_Jv_RegisterClasses\n")
m.REFERENCE_LIBS = root / "no-reference"
m.BACKUPS = root / "backups"
m.TESTED_LIBS = root / "tested-libs.txt"      # not there until the test below
m.PASSWORD_FILE = root / "no-password-file"   # never the real installer/password.txt

total = failed = 0


def ok(condition, label):
    global total, failed
    total += 1
    failed += not condition
    print(("  ok   " if condition else "  FAIL ") + label, flush=True)


def act(action, answer="YES", password=PASSWORD):
    m.getpass.getpass = lambda prompt: password
    builtins.input = lambda prompt: answer
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        code = m.main([action, "--ip", "127.0.0.1", "--port", str(PORT)])
    if action == "install" and m.BACKUPS.exists():   # backups are named by the second
        shutil.rmtree(m.BACKUPS)
    return code, out.getvalue()


print("connect and check")
code, out = act("check", password="other")
ok(code == 1 and "Wrong password" in out, "a wrong password is refused")
code, out = act("check")
ok(code == 0 and "Everything is in order" in out, "check passes")
ok("reader: all 3 symbols" in out, "check looks at the reader's libraries")
ok(not home.exists(), "check writes nothing")

print("tried version")
m.TESTED_LIBS.write_text("".join(f"{hashlib.sha256((libs / n).read_bytes()).hexdigest()} {n}\n" for n in APP_SYMBOLS))
code, out = act("check")
ok(code == 0 and "different version" not in out, "the tried libraries: no warning")
m.TESTED_LIBS.write_text("0" * 64 + " libAppFramework.A.so\n")
code, out = act("check")
ok(code == 0 and "libAppFramework.A.so: a different version" in out, "another version: allowed, with a warning")
asked = []
real_confirm, m.confirm = m.confirm, lambda question, assume: asked.append(question) or False
code, out = act("install")
m.confirm = real_confirm
ok(code == 1 and asked and asked[0].startswith("WARNING") and not home.exists(), "the warning is in the question before install")
shutil.rmtree(m.BACKUPS, ignore_errors=True)
m.TESTED_LIBS = root / "no-tested-libs"

print("password file")
m.PASSWORD_FILE = root / "password.txt"
m.PASSWORD_FILE.write_bytes(b"\xef\xbb\xbf" + PASSWORD.encode() + b"\r\nsecond line\n")
code, out = act("check", password="not asked")
ok(code == 0 and "password.txt" in out, "the first line of the file is used (BOM and CRLF)")
m.PASSWORD_FILE = root / "no-password-file"

print("refusals")
good = (libs / "libAppFramework.A.so").read_bytes()
(libs / "libAppFramework.A.so").write_bytes(elf("app_one"))
code, out = act("install")
ok(code == 1 and "symbols are missing" in out and not home.exists(), "iDrive library without a needed symbol: no install")
(libs / "libAppFramework.A.so").write_bytes(good)
keep = (root / "lib/libcpp.so.4").read_bytes()
(root / "lib/libcpp.so.4").unlink()
code, out = act("install")
ok(code == 1 and "libcpp.so.4 not found" in out and not home.exists(), "reader library missing: no install")
(root / "lib/libcpp.so.4").write_bytes(elf("something_else"))
code, out = act("install")
ok(code == 1 and "reader" in out and "missing" in out and not home.exists(), "reader library without a symbol: no install")
(root / "lib/libcpp.so.4").write_bytes(keep)
other.write_text("<plugin><id>233</id></plugin>")
code, out = act("install")
ok(code == 1 and "id 233" in out and not home.exists(), "another plugin with the same id: no install")
other.write_text("<plugin><id>224</id></plugin>")
code, out = act("install", answer="no")
ok(code == 1 and "Cancelled" in out and not home.exists(), "without YES: no install")

print("a copy that goes wrong")
fault["drop_on"] = "cat > /var/opt/hmi/data/rw/Plugins/CarF10/nbt_sport.tmp"
code, out = act("install")
ok(code == 1 and "connection" in out, "cable pulled half way: a clear message")
ok(not (home / "armed").exists() and not (home / m.MANIFEST).exists(), "no manifest and no armed, so iDrive does not load it")
fault["drop_on"] = None
code, out = act("status")
ok("Incomplete" in out, "status says it is incomplete")
fault["corrupt"] = "dpf-dids.cfg.tmp"
code, out = act("install")
ok(code == 1 and "different" in out and not (home / "armed").exists(), "a damaged file is detected, not activated")
fault["corrupt"] = None

print("install")
(home / "disabled").write_text("1")
issued.clear()
code, out = act("install")
ok(code == 0, "install passes")
ok(all((home / f).read_bytes() == (m.PAYLOAD_DIR / f).read_bytes() for f in m.FILES), "every file identical to the build")
ok((home / "armed").read_bytes() == b"1\n" and not (home / "disabled").exists(), "armed written, old markers removed")
ok(sorted(p.name for p in home.iterdir()) == sorted(m.FILES + ["armed"]), "nothing else on the car")
ok(any("chmod 0755" in c and "nbt_sport.tmp" in c for c in issued), "the reader is executable")
ok(max(i for i, c in enumerate(issued) if "CarF10.manifest.tmp" in c and "mv" in c)
   < max(i for i, c in enumerate(issued) if "armed.tmp" in c and "mv" in c), "armed comes after the manifest")
ok(other.read_text() == "<plugin><id>224</id></plugin>", "the other plugin is untouched")
code, out = act("status")
ok(code == 0 and "Installed and active" in out, "status: installed")
(ram / "car-f10-page.log").write_text("97.6 ready\n")
(ram / "car-f10-reader.log").write_text("reader started\n")
code, out = act("status")
ok("97.6 ready" in out and "reader started" in out, "status shows both logs")

print("restart")
hu = m.headunit_restart
car_net = {"answers": ["127.0.0.1"], "reply": b"\x51\x01", "requests": []}
udp = {}
for address in ("127.0.0.1", "127.0.0.2"):
    udp[address] = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    udp[address].bind((address, hu.IDENT_PORT if address != "127.0.0.1" else 0))
    hu.IDENT_PORT = udp[address].getsockname()[1]
tcp = socket.socket()
tcp.bind(("127.0.0.1", 0))
tcp.listen(5)
hu.BROADCAST, hu.HSFZ_PORT = "127.0.0.1", tcp.getsockname()[1]


def discovery():
    while True:
        _, client = udp["127.0.0.1"].recvfrom(100)
        for address in car_net["answers"]:
            udp[address].sendto(b"\0\0\0\x32\0\x04DIAGADR10BMWMAC000000000000BMWVINSECRETVIN12345678", client)


def diagnostics():
    while True:
        conn, _ = tcp.accept()
        with conn, contextlib.suppress(OSError):
            request = conn.recv(100)
            car_net["requests"].append(request)
            conn.sendall(hu.frame(0x0002, request[6:]))
            conn.sendall(hu.frame(0x0001, bytes((0x63, 0xF4)) + car_net["reply"]))
            conn.recv(100)


for target in (discovery, diagnostics):
    threading.Thread(target=target, daemon=True).start()


def fresh_start():
    """as after the first start of a new install, before the app has proven itself"""
    (home / "attempt").write_text("1\n")
    (ram / "car-f10-page.log").write_text("4.100 load: attempt recorded\n")


fresh_start()
(home / "active").write_text("1\n")
code, out = act("restart")
ok(code == 0 and "is restarting" in out, "restart: accepted")
ok(car_net["requests"] == [bytes.fromhex("000000040001f4631101")], "one request: hard reset of the head unit, nothing else")
ok(not (home / "attempt").exists() and not (home / "active").exists(), "a start not yet proven is not held against the app")
ok("SECRETVIN" not in out, "the VIN in the gateway's answer is not shown")
fresh_start()
car_net["reply"] = b"\x7f\x11\x22"
code, out = act("restart")
ok(code == 1 and "refused" in out and "Nothing was restarted" in out, "a refused reset says so")
ok((home / "attempt").read_bytes() == b"1\n", "and the guard's mark is put back")
car_net["reply"], car_net["requests"] = b"\x51\x01", []
code, out = act("restart", answer="no")
ok(code == 1 and "Cancelled" in out and not car_net["requests"] and (home / "attempt").exists(), "without YES: nothing is sent")
car_net["answers"] = []
code, out = act("restart")
ok(code == 1 and "did not answer" in out and not car_net["requests"] and (home / "attempt").exists(),
   "no gateway: nothing is sent")
car_net["answers"] = ["127.0.0.1", "127.0.0.2"]
code, out = act("restart")
ok(code == 1 and "More than one car" in out and not car_net["requests"], "two cars on the network: nothing is sent")
car_net["answers"] = ["127.0.0.1"]
(home / "disabled").write_text("1\n")
code, out = act("restart")
ok(code == 0 and (home / "attempt").exists() and (home / "disabled").exists(), "an app already disabled stays as it is")
for name in ("attempt", "disabled"):
    (home / name).unlink()

print("backup")
code, out = act("backup")
ok(code == 0 and len(list(m.BACKUPS.glob("*/Plugins/OtherPlugin/OtherPlugin.manifest"))) == 1, "backup holds the plugins")
ok(len(list(m.BACKUPS.glob("*/libAppFramework.A.so"))) == 1, "backup holds the iDrive libraries")

print("uninstall")
(ram / "car-f10-loaded").write_text("")
code, out = act("uninstall", answer="no")
ok(code == 1 and (home / "armed").exists(), "without YES: stays active")
code, out = act("uninstall")
ok(code == 0 and "step 1 of 2" in out and not (home / "armed").exists() and (home / m.LIBRARY).exists(),
   "step 1 switches it off, the loaded library stays")
code, out = act("uninstall")
ok(code == 0 and "not been restarted" in out and (home / m.LIBRARY).exists(), "without a restart it waits")
for f in ram.iterdir():   # a restart empties the RAM disk
    f.unlink()
(home / "note.txt").write_text("mine")
code, out = act("uninstall")
ok(code == 0 and "folder is kept" in out and [p.name for p in home.iterdir()] == ["note.txt"], "a foreign file is kept")
(home / "note.txt").unlink()
code, out = act("uninstall")
ok(code == 0 and not home.exists(), "step 2 removes the folder")
code, out = act("uninstall")
ok(code == 0 and "Nothing to do" in out, "a second time: nothing to do")

shutil.rmtree(root)
print(f"\n{total} checks, {failed} failures")
sys.exit(bool(failed))
