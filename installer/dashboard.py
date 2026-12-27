# SPDX-License-Identifier: GPL-3.0-only
"""Install / remove the F10 Dashboard app on a BMW NBT head unit over ENET (SSH).

usage: python installer/dashboard.py {check,backup,install,status,restart,uninstall} [--ip ADDRESS] [--port N] [--user NAME]

It writes to one place on the car only: /var/opt/hmi/data/rw/Plugins/CarF10/ (plus a marker in /fs/ram3).
The write steps follow the Apps Manager of myNBT-iD4-Apps: a .tmp file, read it back, mv; `armed` comes last.
"""
import argparse
import datetime
import getpass
import hashlib
import re
import shlex
import socket
import struct
import sys
from pathlib import Path

import paramiko

import headunit_restart

ROOT = Path(__file__).resolve().parents[1]
NAME, TITLE, ETCH_ID, PREFIX = "CarF10", "Dashboard", "233", "car-f10"
PAYLOAD_DIR = ROOT / "build/car-f10/page/payload"
SYMBOLS = ROOT / "build/car-f10/reader/symbols.txt"
BUILD_COMMAND = r"python -B apps\car-f10\build.py --fw <folder with the head unit's libraries>  (see docs/BUILD.md)"
PLUGINS = "/var/opt/hmi/data/rw/Plugins"
HOME = f"{PLUGINS}/{NAME}"
HMI_LIBS = {"libAppFramework.A.so": "/opt/hmi/lib/libAppFramework.A.so",
            "libCoreFramework.A.so": "/opt/hmi/lib/libCoreFramework.A.so"}
RAM = "/fs/ram3"
# optional: the libraries the app was linked against, only to say whether the car has the very same ones
REFERENCE_LIBS = ROOT / "local/hmi-libs"
# SHA-256 of the iDrive libraries on the car the app was tried on; another version is allowed, but said out loud
TESTED_LIBS = Path(__file__).resolve().parent / "tested-libs.txt"
BACKUPS = ROOT / "backups"
PASSWORD_FILE = Path(__file__).resolve().parent / "password.txt"

LIBRARY = f"lib{NAME}.so"
MANIFEST = f"{NAME}.manifest"
# the manifest is last: an interrupted copy leaves a folder that iDrive does not load
FILES = [LIBRARY, f"{NAME}.xml", f"{NAME}_ALL_Images.zip", f"{NAME}_ALL_Texts.zip", "nbt_sport", "dpf-dids.cfg", "plan.cfg",
         MANIFEST]
EXECUTABLE = [LIBRARY, "nbt_sport"]
FLAGS = ["armed", "attempt", "disabled", "proven", "active", "displayed"]
MANAGED = FILES + FLAGS
MANAGED += [f + ".tmp" for f in MANAGED]
PAGE_LOG = f"{RAM}/{PREFIX}-page.log"
READER_LOG = f"{RAM}/{PREFIX}-reader.log"
PENDING = f"{RAM}/{PREFIX}-uninstall"
LOADED = f"{RAM}/{PREFIX}-loaded"

# the libraries the reader program (nbt_sport) needs, and where they are looked for on the head unit
READER_LIBS = {"libc.so.3": ["/proc/boot", "/boot/lib", "/lib", "/usr/lib"],
               "libm.so.2": ["/lib", "/usr/lib", "/proc/boot", "/boot/lib"],
               "libcpp.so.4": ["/lib", "/usr/lib", "/proc/boot", "/boot/lib"]}
READER_WEAK = {"_Jv_RegisterClasses"}  # a weak symbol, absent from the BMW libraries too


class Stop(Exception):
    pass


untested = []  # the iDrive libraries of the last check that differ from the tried ones


def tested_hashes():
    try:
        lines = TESTED_LIBS.read_text().splitlines()
    except OSError:
        return {}
    return {name: digest for digest, name in (line.split() for line in lines if line.strip())}


def q(path):
    return shlex.quote(path)


def root_password():
    """The first line of installer/password.txt when there is one, else typed at the keyboard."""
    try:
        text = PASSWORD_FILE.read_text(encoding="utf-8-sig")
    except (OSError, UnicodeDecodeError):
        text = ""
    line = text.split("\n")[0].rstrip("\r")
    if line:
        print(f"Root password read from {PASSWORD_FILE.name}")
        return line
    return getpass.getpass("Root password of the head unit: ")


class Car:
    def __init__(self, host, ports, user, password):
        errors = []
        for port in ports:
            client = paramiko.SSHClient()
            client.set_missing_host_key_policy(paramiko.AutoAddPolicy())
            try:
                client.connect(host, port=port, username=user, password=password, timeout=8,
                               banner_timeout=15, auth_timeout=20, allow_agent=False, look_for_keys=False)
            except paramiko.AuthenticationException:
                raise Stop("Wrong password or user name.")
            except (OSError, socket.timeout, paramiko.SSHException) as e:
                errors.append(f"  port {port}: {e}")
                client.close()
                continue
            self.client = client
            print(f"Connected to {user}@{host}:{port}")
            return
        raise Stop(f"Cannot connect to {host}. ENET cable, ignition on, right IP address?\n" + "\n".join(errors))

    def run(self, command, stdin=b"", check=True, timeout=120):
        chan = self.client.get_transport().open_session()
        chan.settimeout(timeout)
        chan.exec_command(command)
        if stdin:
            chan.sendall(stdin)
        chan.shutdown_write()
        out = chan.makefile("rb").read()
        err = chan.makefile_stderr("rb").read()
        code = chan.recv_exit_status()
        chan.close()
        if code == -1:
            raise EOFError(f"no answer to: {command}")
        if check and code != 0:
            raise Stop(f"A command failed on the head unit ({code}): {command}\n{err.decode('latin1').strip()}")
        return code, out

    def test(self, kind, path):
        code, _ = self.run(f"test {kind} {q(path)}", check=False)
        if code not in (0, 1):
            raise Stop(f"Cannot check {path} (code {code})")
        return code == 0

    def ls(self, path):
        _, out = self.run(f"ls -a {q(path)}")
        names = [n.rstrip("/") for n in out.decode("latin1").splitlines()]
        return [n for n in names if n and n not in (".", "..")]

    def read(self, path):
        for _ in range(3):
            _, first = self.run(f"cat {q(path)}", timeout=300)
            _, second = self.run(f"cat {q(path)}", timeout=300)
            if first == second:
                return first
        raise Stop(f"Cannot read {path} the same way twice")

    def remove(self, name):
        assert name in MANAGED, name
        self.run(f"rm -f {q(HOME + '/' + name)}")

    def write(self, name, data):
        assert name in MANAGED, name
        target = f"{HOME}/{name}"
        temp = target + ".tmp"
        self.run(f"rm -f {q(temp)}")
        self.run(f"cat > {q(temp)}", stdin=data)
        _, back = self.run(f"cat {q(temp)}")
        if back != data:
            self.run(f"rm -f {q(temp)}", check=False)
            raise Stop(f"{name} arrived different on the head unit. Nothing was activated.")
        mode = "0755" if name in EXECUTABLE else "0644"
        self.run(f"chmod {mode} {q(temp)} && mv {q(temp)} {q(target)}")


def exports(data):
    """The symbols an ELF32 file exports, read through PT_DYNAMIC."""
    phoff = struct.unpack_from("<I", data, 28)[0]
    phes, phn = struct.unpack_from("<2H", data, 42)
    loads, dyn = [], None
    for i in range(phn):
        t, off, va, _, fs = struct.unpack_from("<5I", data, phoff + i * phes)
        if t == 1:
            loads.append((va, off, fs))
        if t == 2:
            dyn = (off, fs)
    at = lambda a: next(o + a - v for v, o, s in loads if v <= a < v + s)
    tags = {}
    for p in range(dyn[0], dyn[0] + dyn[1], 8):
        k, v = struct.unpack_from("<2I", data, p)
        if k == 0:
            break
        tags[k] = v
    found = set()
    for i in range(1, struct.unpack_from("<2I", data, at(tags[4]))[1]):
        nm, _, _, info, _, idx = struct.unpack_from("<3I2BH", data, at(tags[6]) + 16 * i)
        if nm and idx and info >> 4:
            s = at(tags[5]) + nm
            found.add(data[s:data.index(b"\0", s)].decode())
    return found


def check_reader(car, problems):
    """The reader runs as a program of its own and needs libc, libm and libcpp.so.4 on the head unit."""
    needed = set(SYMBOLS.read_text().split()) - READER_WEAK
    found, complete = set(), True
    for lib, folders in READER_LIBS.items():
        path = next((f"{d}/{lib}" for d in folders if car.test("-f", f"{d}/{lib}")), None)
        if path is None:
            complete = False
            problems.append(f"{lib} not found on the head unit (looked in {', '.join(folders)}); the reader would not start")
            print(f"  [X] {lib}: not in {', '.join(folders)}")
            continue
        try:
            found |= exports(car.read(path))
            print(f"  [ok] {lib}: {path}")
        except (struct.error, StopIteration, KeyError, TypeError, ValueError) as e:
            complete = False
            problems.append(f"{path}: cannot read it ({e!r})")
            print(f"  [X] {lib}: cannot read it")
    if not complete:
        return
    missing = sorted(needed - found)
    if missing:
        problems.append(f"reader: {len(missing)} symbols are missing from the head unit's libraries, e.g. {missing[0]}")
        print(f"  [X] reader: {len(missing)} symbols are missing from the head unit's libraries")
    else:
        print(f"  [ok] reader: all {len(needed)} symbols have a provider on the head unit")


def check(car):
    """Reads only. Returns the reasons why the app must NOT be installed."""
    problems = []
    untested.clear()
    tried = tested_hashes()
    print(f"\n--- Check for {TITLE} (read only)")
    for path in [PAYLOAD_DIR / f for f in FILES + ["symbols.txt"]] + [SYMBOLS]:
        if not path.is_file():
            raise Stop(f"Missing {path}. Build the app first: {BUILD_COMMAND}")
    needed = {}
    for line in (PAYLOAD_DIR / "symbols.txt").read_text().splitlines():
        lib, symbol = line.split()
        needed.setdefault(lib, set()).add(symbol)
    for lib, path in HMI_LIBS.items():
        if not car.test("-f", path):
            problems.append(f"{path} does not exist")
            print(f"  [X] {lib}: missing at {path}")
            continue
        data = car.read(path)
        try:
            missing = sorted(needed.get(lib, set()) - exports(data))
        except (struct.error, StopIteration, KeyError, TypeError, ValueError) as e:
            problems.append(f"{lib}: cannot read it ({e!r})")
            print(f"  [X] {lib}: cannot read it")
            continue
        ref = REFERENCE_LIBS / lib
        same = ref.is_file() and hashlib.sha256(ref.read_bytes()).digest() == hashlib.sha256(data).digest()
        if missing:
            problems.append(f"{lib}: {len(missing)} symbols are missing, e.g. {missing[0]}")
            print(f"  [X] {lib}: {len(missing)} symbols the app needs are missing")
        else:
            note = "the same file the app was built against" if same else "has every symbol the app needs"
            print(f"  [ok] {lib}: {note}")
            if lib in tried and hashlib.sha256(data).hexdigest() != tried[lib]:
                untested.append(lib)
                print(f"  [!] {lib}: a different version from the car the app was tried on")
    check_reader(car, problems)
    if not car.test("-d", RAM):
        problems.append(f"{RAM} does not exist")
        print(f"  [X] {RAM} is missing (the startup guard needs it)")
    else:
        print(f"  [ok] {RAM}")
    if car.test("-L", HOME):
        problems.append(f"{HOME} is a symbolic link")
    if car.test("-d", PLUGINS):
        others = [n for n in car.ls(PLUGINS) if n != NAME]
        print(f"  [ok] {PLUGINS}: " + (", ".join(others) if others else "no other plugin"))
        for other in others:
            manifest = f"{PLUGINS}/{other}/{other}.manifest"
            if car.test("-f", manifest):
                ids = re.findall(r"<id>\s*(\d+)\s*</id>", car.read(manifest).decode("latin1"))
                if ETCH_ID in ids:
                    problems.append(f"the plugin {other} already uses the id {ETCH_ID}")
                    print(f"  [X] {other} uses the same plugin id ({ETCH_ID})")
    else:
        print(f"  [i] {PLUGINS} does not exist yet, installing creates it")
    if car.test("-e", PENDING):
        problems.append("an uninstall is unfinished: restart the head unit, then run 'uninstall'")
        print("  [X] unfinished uninstall")
    print("  [i] The coding (REMOTE_HMI, TERMINAL_UI) cannot be checked from here. Check it in E-Sys.")
    return problems


def walk(car, remote, local, depth=0):
    count = 0
    local.mkdir(parents=True, exist_ok=True)
    for name in car.ls(remote):
        path = f"{remote}/{name}"
        if car.test("-L", path):
            continue
        if car.test("-d", path):
            if depth < 5:
                count += walk(car, path, local / name, depth + 1)
        elif car.test("-f", path):
            (local / name).write_bytes(car.read(path))
            count += 1
    return count


def backup(car):
    stamp = datetime.datetime.now().strftime("%Y-%m-%d_%H-%M-%S")
    target = BACKUPS / stamp
    target.mkdir(parents=True)
    print(f"\n--- Backup to {target}")
    count = 0
    if car.test("-d", PLUGINS):
        count += walk(car, PLUGINS, target / "Plugins")
    for lib, path in HMI_LIBS.items():
        if car.test("-f", path):
            (target / lib).write_bytes(car.read(path))
            count += 1
    print(f"  {count} files copied (the Plugins folder and the two iDrive libraries)")


def confirm(question, assume):
    if assume:
        return True
    return input(f"\n{question}\nType YES to continue: ").strip().upper() == "YES"


def install(car, assume):
    problems = check(car)
    if problems:
        raise Stop("Not installing:\n  - " + "\n  - ".join(problems))
    backup(car)
    question = f"Copy the {TITLE} app to {HOME} and activate it."
    if untested:
        question = ("WARNING: your head unit has a different software version from the one this app was tried on "
                    f"({', '.join(untested)}). It has the symbols the app needs, but nobody has run it there.\n\n") + question
    if not confirm(question, assume):
        raise Stop("Cancelled. Nothing was changed on the car.")
    print("\n--- Install")
    payload = {f: (PAYLOAD_DIR / f).read_bytes() for f in FILES}
    if not car.test("-d", HOME):
        car.run(f"mkdir -p {q(HOME)}")
    for name in MANAGED:
        path = f"{HOME}/{name}"
        if car.test("-L", path) or (car.test("-e", path) and not car.test("-f", path)):
            raise Stop(f"{path} is not a plain file. Stopping.")
    car.remove("armed")
    car.remove(MANIFEST)
    car.run(f"chmod 0755 {q(HOME)}")
    for name in FILES:
        car.write(name, payload[name])
        print(f"  [ok] {name}  ({len(payload[name])} bytes, read back identical)")
    for name in FLAGS:
        if name != "armed":
            car.remove(name)
            car.remove(name + ".tmp")
    car.write("armed", b"1\n")
    print("""  [ok] activated

Now:
  1. Restart iDrive: press 'Restart iDrive', or hold the volume button for about 30 seconds until the screen goes dark.
  2. Leave it on for at least 5 minutes. Do NOT restart it during that time, or the app disables itself.
  3. Open Vehicle information > Dashboard (or the name you set in the editor).
  4. Check the reverse camera and PDC before you drive off.""")


def forgive_start(car):
    """a restart the person asks for is no failed start, also before a newly installed app has proven itself. Takes
    away the marks the startup guard would read as a failure and returns their names, to put back if nothing restarts.
    A mark left by an earlier start has already disabled the app, and then everything stays as it is"""
    if not car.test("-d", HOME) or car.test("-e", f"{HOME}/disabled"):
        return []
    marks = []
    if car.test("-f", f"{HOME}/attempt") and car.test("-f", PAGE_LOG):
        _, log = car.run(f"cat {q(PAGE_LOG)}")
        if b"load: attempt recorded" in log:
            marks.append("attempt")
    if car.test("-f", f"{HOME}/active") and not car.test("-e", f"{HOME}/displayed"):
        marks.append("active")
    for name in marks:
        car.remove(name)
    return marks


def restart(car, assume):
    print("\n--- Restart")
    local = car.client.get_transport().sock.getsockname()[0]
    if not confirm("Restart the head unit now? Only with the car standing still: the screen, the sound, the camera and "
                   "the parking display are gone for about a minute.", assume):
        raise Stop("Cancelled. Nothing was restarted.")
    by_hand = "Hold the volume button about 30 seconds instead."
    found = headunit_restart.gateways(local)
    if not found:
        raise Stop("The car's gateway did not answer, so nothing was restarted. " + by_hand)
    if len(found) > 1:
        raise Stop("More than one car answered on this network, so nothing was restarted.")
    marks = forgive_start(car)
    try:
        headunit_restart.reset(found[0], local)
    except headunit_restart.Refused as e:
        for name in marks:
            car.write(name, b"1\n")
        raise Stop(f"{e}\nNothing was restarted. {by_hand}")
    except headunit_restart.Unconfirmed as e:
        raise Stop(f"{e}\nIf the screen does not go dark within a minute, hold the volume button about 30 seconds.")
    print("  [ok] the head unit accepted the reset and is restarting.")


def status(car):
    print("\n--- Status")
    if not car.test("-d", HOME):
        print(f"  {TITLE} is not installed.")
        return
    present = set(car.ls(HOME))
    missing = [f for f in FILES if f not in present]
    if car.test("-e", PENDING):
        print("  Uninstall started: restart the head unit, then run 'uninstall' again.")
    elif "disabled" in present:
        print("  DISABLED by the startup guard (a start did not end well). See the log below.")
    elif missing or "armed" not in present:
        print("  Incomplete installation" + (": missing " + ", ".join(missing) if missing else ""))
    else:
        print("  Installed and active.")
    print("  Files: " + ", ".join(sorted(present)))
    if car.test("-f", PAGE_LOG):
        for title, path in (("App log (since the last start)", PAGE_LOG), ("Reader log (since the last start)", READER_LOG)):
            if car.test("-f", path):
                _, log = car.run(f"cat {q(path)}")
                print(f"\n  {title}:")
                for line in log.decode("latin1").splitlines()[-40:]:
                    print("    " + line)
    else:
        print("  No log: iDrive has not loaded the app since it last started "
              "(not restarted yet, or the REMOTE_HMI / TERMINAL_UI coding is missing).")


def uninstall(car, assume):
    print("\n--- Uninstall")
    if not car.test("-d", HOME):
        print(f"  {TITLE} is not installed. Nothing to do.")
        return
    if car.test("-L", HOME):
        raise Stop(f"{HOME} is a symbolic link. Removing nothing.")
    present = car.ls(HOME)
    loaded = car.test("-e", LOADED)
    active = "armed" in present or MANIFEST in present
    if active and loaded or car.test("-e", PENDING):
        if car.test("-e", PENDING):
            print("  The app is already switched off, but the head unit has not been restarted yet.")
        else:
            if not confirm(f"Switch off the {TITLE} app. Its files are removed after a restart.", assume):
                raise Stop("Cancelled. Nothing was changed on the car.")
            car.run(f"touch {q(PENDING)}")
            car.remove("armed")
            car.remove(MANIFEST)
            print("  [ok] switched off (step 1 of 2)")
        print("  Restart iDrive (hold the volume button about 30 s), then run 'uninstall' again to remove the files.")
        return
    unknown = sorted(set(present) - set(MANAGED))
    if not confirm(f"Remove the files of the {TITLE} app from {HOME}.", assume):
        raise Stop("Cancelled. Nothing was changed on the car.")
    car.remove("armed")
    car.remove(MANIFEST)
    for name in MANAGED:
        car.remove(name)
    if unknown:
        print(f"  [!] The folder is kept, it holds files that are not this app's: {', '.join(unknown)}")
    elif car.ls(HOME):
        raise Stop(f"Files are left in {HOME}: {', '.join(car.ls(HOME))}")
    else:
        car.run(f"rm -r {q(HOME)}")  # the head unit has no rmdir; the folder was checked to be empty
    print(f"  [ok] {TITLE} is uninstalled.")


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("action", choices=["check", "backup", "install", "status", "restart", "uninstall"])
    p.add_argument("--ip", default="169.254.199.99")
    p.add_argument("--port", type=int, help="by default 22 is tried, then 31")
    p.add_argument("--user", default="root")
    a = p.parse_args(argv)
    try:
        car = Car(a.ip, [a.port] if a.port else [22, 31], a.user, root_password())
        if a.action == "check":
            problems = check(car)
            print("\nEverything is in order for installing." if not problems else
                  "\nDo NOT install yet:\n  - " + "\n  - ".join(problems))
        elif a.action == "backup":
            backup(car)
        elif a.action == "install":
            install(car, False)
        elif a.action == "status":
            status(car)
        elif a.action == "restart":
            restart(car, False)
        else:
            uninstall(car, False)
    except Stop as e:
        print(f"\n{e}")
        return 1
    except (paramiko.SSHException, OSError, EOFError) as e:
        print(f"\nLost the connection to the head unit: {e!r}\nRun 'status' once it reconnects.")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
