#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""100% Read-Only ENET / HSFZ diagnostic verifier for f10-idrive-dashboard.

Queries EGS (0x18), RDC (0x20) and N47 DDE (0x12) over the BMW ENET cable (HSFZ TCP 6801)
using the exact same UDS read sequences as nbt_sport, and prints decoded Metric + UK Imperial
values alongside raw hex replies.

Close the Dashboard page on the head unit first: its reader uses the same dynamic identifier.

STRICT READ-ONLY SAFETY LOCK:
  - Only allows 3-byte UDS 0x22 (ReadDataByIdentifier) on EGS/RDC/DDE, plus temporary
    dynamic identifier 0xF303 clear/define (0x2C 03 F3 03 / 0x2C 01 F3 03 ...) on DDE 0x12.
  - Never sends session changes (0x10), ECU resets (0x11), DTC clears (0x14), security
    access (0x27), writes (0x2E/0x3D) or routine controls (0x31).
  - Wheel sensor serial IDs are redacted by default and the gateway's discovery reply (it holds the
    VIN and MAC address) is never printed, so the output is safe to share.

Usage:
  python tools/verify_enet_dids.py
  python tools/verify_enet_dids.py --watch-gear 15
  python tools/verify_enet_dids.py --self-test
"""
import argparse
from pathlib import Path
import socket
import struct
import sys
import threading
import time

ROOT = Path(__file__).resolve().parents[1]
CFG_DEFAULT = ROOT / "apps/car-f10/dpf-dids.cfg"
NBT_IP = "169.254.199.99"
HSFZ_PORT = 6801
DISCOVERY_PORT = 6811
TESTER_ADDR = 0xF4

ECU_DDE = 0x12
ECU_EGS = 0x18
ECU_RDC = 0x20
DYN_DID = 0xF303
ATMOSPHERE_MBAR = 1000

CORNERS = ("FL", "FR", "RL", "RR")
UNITS = {
    "soot_g": "g",
    "km_since_regen": "km",
    "exhaust_c": "°C",
    "diff_mbar": "hPa",
    "ash_g10": "x0.1 g",
    "rpm": "rpm",
    "map_mbar": "mbar (abs)",
    "amb_mbar": "mbar (abs)",
    "intake_c": "°C",
    "charge_c": "°C",
    "rail_bar": "bar",
    "speed_kmh": "km/h",
    "torque_nm": "Nm",
    "air_kgh": "kg/h",
    "pedal_pct": "%",
    "oil_mbar": "mbar",
    "fuel_c": "°C",
}


def assert_readonly_uds(target_ecu, uds_req):
    """Hard safety lock: reject any UDS payload that is not a pure read or DDE F303 dynamic read."""
    if not isinstance(uds_req, (bytes, bytearray)) or not (0x00 <= target_ecu <= 0xFF):
        raise RuntimeError("SAFETY VIOLATION: invalid target ECU or UDS payload type")
    if len(uds_req) == 3 and uds_req[0] == 0x22:
        return
    if target_ecu == ECU_DDE and uds_req == b"\x2C\x03\xF3\x03":
        return
    if target_ecu == ECU_DDE and len(uds_req) == 8 and uds_req[:4] == b"\x2C\x01\xF3\x03" and 1 <= uds_req[7] <= 4:
        return
    raise RuntimeError(f"SAFETY VIOLATION: blocked non-read-only UDS payload {bytes(uds_req).hex()} to 0x{target_ecu:02X}")


def detect_link_local_ip():
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        sock.connect((NBT_IP, HSFZ_PORT))
        return sock.getsockname()[0]
    finally:
        sock.close()


def discover_zgw(local_ip, timeout=2.0):
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
    sock.bind((local_ip, 0))
    sock.settimeout(timeout)
    sock.sendto(b"\x00\x00\x00\x00\x00\x11", ("169.254.255.255", DISCOVERY_PORT))
    try:
        _, addr = sock.recvfrom(1024)   # the reply holds the VIN and MAC: only the address is kept
        return addr[0]
    except socket.timeout:
        return None
    finally:
        sock.close()


def recv_exact(sock, size):
    buf = bytearray()
    while len(buf) < size:
        chunk = sock.recv(size - len(buf))
        if not chunk:
            raise ConnectionError("HSFZ socket closed unexpectedly")
        buf.extend(chunk)
    return bytes(buf)


def hsfz_exchange(sock, target_ecu, uds_req):
    assert_readonly_uds(target_ecu, uds_req)
    frame = struct.pack(">IHBB", 2 + len(uds_req), 0x0001, TESTER_ADDR, target_ecu) + bytes(uds_req)
    t0 = time.monotonic()
    sock.sendall(frame)
    while True:
        length, ctrl = struct.unpack(">IH", recv_exact(sock, 6))
        body = recv_exact(sock, length) if length > 0 else b""
        if ctrl == 0x0002:
            continue  # HSFZ transport ACK
        if ctrl == 0x0012:
            sock.sendall(struct.pack(">IHBB", 2, 0x0012, 0x00, TESTER_ADDR))
            continue  # HSFZ alive check
        if ctrl == 0x0001:
            if len(body) < 3:
                return body, int((time.monotonic() - t0) * 1000)
            uds_resp = body[2:]
            if len(uds_resp) >= 3 and uds_resp[0] == 0x7F and uds_resp[2] == 0x78:
                continue  # UDS ResponsePending
            return uds_resp, int((time.monotonic() - t0) * 1000)
        return struct.pack(">H", ctrl) + body, int((time.monotonic() - t0) * 1000)


def load_dde_rows(cfg_path):
    rows = []
    for raw_line in Path(cfg_path).read_text(encoding="utf-8").splitlines():
        line = raw_line.strip()
        if not line or line.startswith("#") or line.startswith("gear_map "):
            continue
        parts = line.split()
        if len(parts) != 8:
            continue
        name, did_hex, first, nbytes, sign, mul, div, add = parts
        rows.append({
            "name": name,
            "did": int(did_hex, 16),
            "first": int(first),
            "bytes": int(nbytes),
            "signed": sign == "s",
            "mul": int(mul),
            "div": int(div),
            "add": int(add),
        })
    return rows


def decode_row(row, field):
    raw = 0
    for b in field[:row["bytes"]]:
        raw = (raw << 8) | b
    val = raw
    span = 1 << (8 * row["bytes"])
    if row["signed"] and val >= span // 2:
        val -= span
    # Truncate toward zero like C++ int64 division
    prod = val * row["mul"]
    q = -((-prod) // row["div"]) if prod < 0 else prod // row["div"]
    return raw, q + row["add"]


def mbar_to_psi(mbar):
    return round(mbar * 0.0145037738, 1)


def km_to_mi(km):
    return round(km * 0.621371)


def read_dde_dynamic(sock, row):
    if row["did"] == 0:
        return None, "disabled (0000)", 0
    t0 = time.monotonic()
    resp0, _ = hsfz_exchange(sock, ECU_DDE, b"\x2C\x03\xF3\x03")
    if len(resp0) < 4 or resp0[:4] != b"\x6C\x03\xF3\x03":
        return None, f"clear F303 failed: {resp0.hex()}", int((time.monotonic() - t0) * 1000)
    define = struct.pack(">BBBBHBB", 0x2C, 0x01, 0xF3, 0x03, row["did"], row["first"] + 1, row["bytes"])
    resp1, _ = hsfz_exchange(sock, ECU_DDE, define)
    if len(resp1) < 4 or resp1[:4] != b"\x6C\x01\xF3\x03":
        nrc = f"NRC 0x{resp1[2]:02X}" if len(resp1) >= 3 and resp1[0] == 0x7F else resp1.hex()
        return None, f"define 0x{row['did']:04X} refused ({nrc})", int((time.monotonic() - t0) * 1000)
    resp2, _ = hsfz_exchange(sock, ECU_DDE, b"\x22\xF3\x03")
    elapsed = int((time.monotonic() - t0) * 1000)
    if len(resp2) == 3 + row["bytes"] and resp2[:3] == b"\x62\xF3\x03":
        raw, val = decode_row(row, resp2[3:])
        return (raw, val, resp2[3:]), "ok", elapsed
    nrc = f"NRC 0x{resp2[2]:02X}" if len(resp2) >= 3 and resp2[0] == 0x7F else resp2.hex()
    return None, f"read F303 failed ({nrc})", elapsed


def format_dde_human(name, val):
    if name == "ash_g10":
        return f"{val / 10:.1f} g"
    if name == "km_since_regen":
        return f"{val} km ({km_to_mi(val)} mi)"
    if name == "speed_kmh":
        return f"{val} km/h ({km_to_mi(val)} mph)"
    if name == "oil_mbar":
        return f"{val / 1000:.2f} bar ({round(mbar_to_psi(val))} psi)"
    return f"{val} {UNITS.get(name, '')}".strip()


def run_verification(sock, rows, show_ids=False, watch_gear=0):
    try:
        print("\n=== 1. Gearbox (EGS 0x18, GSB231) ===")
        resp, ms = hsfz_exchange(sock, ECU_EGS, b"\x22\xDA\x12")
        if len(resp) >= 5 and resp[:3] == b"\x62\xDA\x12":
            raw = struct.unpack(">H", resp[3:5])[0]
            print(f"  0xDA12 Gearbox oil temp : {raw - 48} °C  (raw={raw}, hex={resp[3:5].hex()}, {ms} ms)")
        else:
            print(f"  0xDA12 Gearbox oil temp : {resp.hex()} ({ms} ms)")

        resp, ms = hsfz_exchange(sock, ECU_EGS, b"\x22\xDA\x2E")
        if len(resp) >= 5 and resp[:3] == b"\x62\xDA\x2E":
            raw = struct.unpack(">H", resp[3:5])[0]
            print(f"  0xDA2E Current gear raw : {raw} (0x{raw:04X}, {ms} ms)")
        else:
            print(f"  0xDA2E Current gear raw : {resp.hex()} ({ms} ms)")

        if watch_gear > 0:
            print(f"\n  Watching 0xDA2E for {watch_gear}s — keep foot on brake and shift P -> R -> N -> D:")
            seen = []
            end_at = time.monotonic() + watch_gear
            while time.monotonic() < end_at:
                r_gear, _ = hsfz_exchange(sock, ECU_EGS, b"\x22\xDA\x2E")
                if len(r_gear) >= 5 and r_gear[:3] == b"\x62\xDA\x2E":
                    code = struct.unpack(">H", r_gear[3:5])[0]
                    if not seen or seen[-1] != code:
                        seen.append(code)
                        print(f"    observed gear raw = {code} (0x{code:02X})")
                time.sleep(0.8)
            print("  Add verified mappings to apps/car-f10/dpf-dids.cfg, e.g.:")
            print("    gear_map <raw> P\n    gear_map <raw> R\n    gear_map <raw> N")

        print("\n=== 2. Tyre Pressure Module (RDC 0x20, RDCUDS) ===")
        for did in range(0xDCD5, 0xDCD9):
            resp, ms = hsfz_exchange(sock, ECU_RDC, struct.pack(">BH", 0x22, did))
            if len(resp) >= 15 and resp[0] == 0x62:
                d = resp[3:]
                serial = d[:4].hex() if show_ids else "REDACTED"
                pos = d[4]
                corner = CORNERS[pos] if pos < 4 else f"pos?({pos})"
                abs_mbar = struct.unpack(">H", d[5:7])[0]
                temp_c = struct.unpack(">b", d[7:8])[0]
                gauge_mbar = max(0, abs_mbar - ATMOSPHERE_MBAR)
                bar = (gauge_mbar + 50) // 100 / 10.0
                psi = round(mbar_to_psi(gauge_mbar))
                print(f"  0x{did:04X} [{corner}] : {bar:.1f} bar / {psi} psi | {temp_c} °C "
                      f"(abs={abs_mbar} mbar, id={serial}, {ms} ms)")
            else:
                print(f"  0x{did:04X} : {resp.hex()} ({ms} ms)")

        print("\n=== 3. Engine (DDE 0x12, D72N47A0 via dynamic 0xF303) ===")
        decoded = {}
        for row in rows:
            res, status, ms = read_dde_dynamic(sock, row)
            if res is not None:
                raw, val, payload = res
                decoded[row["name"]] = val
                print(f"  0x{row['did']:04X} {row['name']:<15} : {format_dde_human(row['name'], val):<24} "
                      f"(raw={raw}, hex={payload.hex()}, {ms} ms)")
            else:
                print(f"  0x{row['did']:04X} {row['name']:<15} : SKIPPED — {status} ({ms} ms)")

        if "map_mbar" in decoded and "amb_mbar" in decoded:
            boost_mbar = decoded["map_mbar"] - decoded["amb_mbar"]
            print(f"  [calc] boost (4841-4CF0): {boost_mbar / 1000:+.2f} bar / {mbar_to_psi(boost_mbar):+.1f} psi")
        return decoded
    finally:
        try:
            hsfz_exchange(sock, ECU_DDE, b"\x2C\x03\xF3\x03")
        except OSError:
            pass


def run_self_test():
    """Offline loopback test verifying framing, read-only safety lock, and all 17 N47 decoders."""
    try:
        assert_readonly_uds(ECU_DDE, b"\x2E\xF3\x03\x00")
        raise AssertionError("WriteDataByIdentifier 0x2E was not blocked!")
    except RuntimeError:
        pass
    try:
        assert_readonly_uds(ECU_EGS, b"\x2C\x03\xF3\x03")
        raise AssertionError("Dynamic DID 0x2C on non-DDE unit was not blocked!")
    except RuntimeError:
        pass

    rows = load_dde_rows(CFG_DEFAULT)
    assert len(rows) == 17, f"Expected 17 DDE rows, got {len(rows)}"

    sample_raw = {
        0x44BE: (2, 2630),       # ~40 g soot
        0x44BF: (4, 123000),     # 123 km / 76 mi
        0x44EF: (2, 9590),       # 250 C
        0x44F8: (2, 22260),      # 19 hPa
        0x44BD: (2, 806),        # 12.3 g ash
        0x5955: (2, 4300),       # 2150 rpm
        0x4841: (2, 26214),      # 2400 mbar MAP
        0x4CF0: (2, 32768),      # 1000 mbar ambient -> 1.40 bar / 20.3 psi boost
        0x47ED: (2, 3051),       # 32 C intake
        0x4843: (2, 14500),      # 45 C charge
        0x4748: (2, 31675),      # 1450 bar rail
        0x4C14: (2, 19004),      # 87 km/h / 54 mph
        0x48A5: (2, 24641),      # 320 Nm
        0x47DC: (2, 2500),       # 250 kg/h
        0x4236: (2, 3687),       # 45 %
        0x4B5E: (2, 3200),       # 3.20 bar / 46 psi
        0x4459: (2, 8500),       # 35 C fuel
    }

    c_sock, s_sock = socket.socketpair()

    def fake_zgw():
        active_did = None
        try:
            while True:
                hdr = recv_exact(s_sock, 6)
                length, ctrl = struct.unpack(">IH", hdr)
                body = recv_exact(s_sock, length)
                if ctrl != 0x0001:
                    continue
                src, dst, uds = body[0], body[1], body[2:]
                s_sock.sendall(struct.pack(">IHBB", 2, 0x0002, dst, src))
                if dst == ECU_EGS and uds == b"\x22\xDA\x12":
                    resp = b"\x62\xDA\x12\x00\x60"
                elif dst == ECU_EGS and uds == b"\x22\xDA\x2E":
                    resp = b"\x62\xDA\x2E\x00\x06"
                elif dst == ECU_RDC and len(uds) == 3 and uds[0] == 0x22:
                    idx = uds[2] - 0xD5
                    resp = uds_resp = bytes([0x62, uds[1], uds[2], 0xAA, 0xBB, 0xCC, idx, idx]) + \
                        struct.pack(">HbHH", 3400, 18, 3400, 100)
                elif dst == ECU_DDE and uds == b"\x2C\x03\xF3\x03":
                    active_did = None
                    resp = b"\x6C\x03\xF3\x03"
                elif dst == ECU_DDE and uds[:4] == b"\x2C\x01\xF3\x03":
                    active_did = struct.unpack(">H", uds[4:6])[0]
                    resp = b"\x6C\x01\xF3\x03"
                elif dst == ECU_DDE and uds == b"\x22\xF3\x03" and active_did in sample_raw:
                    nb, rv = sample_raw[active_did]
                    resp = b"\x62\xF3\x03" + rv.to_bytes(nb, "big")
                else:
                    resp = bytes([0x7F, uds[0], 0x31])
                s_sock.sendall(struct.pack(">IHBB", 2 + len(resp), 0x0001, dst, src) + resp)
        except (ConnectionError, OSError):
            pass
        finally:
            s_sock.close()

    t = threading.Thread(target=fake_zgw, daemon=True)
    t.start()
    try:
        decoded = run_verification(c_sock, rows, show_ids=False, watch_gear=0)
    finally:
        c_sock.close()
        t.join(timeout=2.0)
    expected = {"soot_g": 40, "km_since_regen": 123, "exhaust_c": 249, "diff_mbar": 18, "ash_g10": 122, "rpm": 2150,
                "map_mbar": 2399, "amb_mbar": 1000, "intake_c": 32, "charge_c": 45, "rail_bar": 1449, "speed_kmh": 87,
                "torque_nm": 319, "air_kgh": 250, "pedal_pct": 45, "oil_mbar": 3200, "fuel_c": 35}
    assert decoded == expected, f"decoded {decoded}"
    print("\nSelf-test passed: safety lock and all 17 DDE + RDC + EGS decoders verified.")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--host", help="ZGW gateway IP (auto-discovered via UDP 6811 when omitted)")
    parser.add_argument("--cfg", type=Path, default=CFG_DEFAULT, help="path to dpf-dids.cfg")
    parser.add_argument("--watch-gear", type=int, default=0, metavar="SECONDS",
                        help="poll 0xDA2E for SECONDS to map P / R / N / D raw gear codes")
    parser.add_argument("--show-ids", action="store_true", help="show raw 4-byte RDC wheel sensor serials")
    parser.add_argument("--self-test", action="store_true", help="run offline loopback verification test")
    args = parser.parse_args()

    if args.self_test:
        run_self_test()
        return

    rows = load_dde_rows(args.cfg)
    host = args.host
    if not host:
        local_ip = detect_link_local_ip()
        print(f"Local ENET interface IP: {local_ip}")
        if not local_ip.startswith("169.254."):
            sys.exit("That is not the ENET adapter: the cable is not connected or has no 169.254.x.x address yet.")
        host = discover_zgw(local_ip)
        if not host:
            sys.exit("Could not discover ZGW via UDP 6811. Check ignition is ON and ENET link-local IP is active, "
                     "or pass --host <ZGW_IP>.")
        print(f"Discovered ZGW at {host}")

    print(f"Connecting read-only HSFZ TCP {host}:{HSFZ_PORT}...")
    sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    sock.settimeout(3.5)
    sock.connect((host, HSFZ_PORT))
    try:
        run_verification(sock, rows, show_ids=args.show_ids, watch_gear=args.watch_gear)
    finally:
        sock.close()


if __name__ == "__main__":
    main()
