# SPDX-License-Identifier: GPL-3.0-only
"""Restart the head unit with a diagnostic reset through the car's gateway over the ENET cable: UDS 11 01 (hardReset)
to the head unit, address 0x63. Never with "shutdown", which can leave it stuck until the battery is disconnected.

Ported from manager/src/nbt/restart.js of myNBT-iD4-Apps by Kamil Bugla (Kammelleon),
https://github.com/Kammelleon/myNBT-iD4-Apps (GPL-3.0-only), which follows the reboot of JayJay3071's installer.
"""
import socket
import struct
import time

BROADCAST = "169.254.255.255"
IDENT_PORT = 6811
HSFZ_PORT = 6801
TESTER, HEAD_UNIT = 0xF4, 0x63
REQUEST = bytes((TESTER, HEAD_UNIT, 0x11, 0x01))      # the only request this module ever sends to a control unit
MESSAGE, ALIVE, ALIVE_ANSWER, FIRST_ERROR = 0x0001, 0x0012, 0x0013, 0x0040


class Refused(Exception):
    """the reset was not taken: nothing restarts"""


class Unconfirmed(Exception):
    """the reset was sent but not answered: the head unit may or may not restart"""


def gateways(local_address, wait=2.5):
    """the addresses of the gateways that answer on the link of local_address. An answer holds the VIN and the MAC
    address of the car: it is not read"""
    found = set()
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
        sock.bind((local_address, 0))
        sock.sendto(struct.pack(">IH", 0, 0x0011), (BROADCAST, IDENT_PORT))
        end = time.monotonic() + wait
        while time.monotonic() < end:
            sock.settimeout(max(0.05, end - time.monotonic()))
            try:
                _, sender = sock.recvfrom(1024)
            except OSError:
                break
            found.add(sender[0])
    return sorted(found)


def frame(control, payload):
    return struct.pack(">IH", len(payload), control) + payload


def receive(sock, size, end):
    data = b""
    while len(data) < size:
        sock.settimeout(max(0.05, end - time.monotonic()))
        if time.monotonic() >= end:
            raise socket.timeout("no answer in time")
        part = sock.recv(size - len(data))
        if not part:
            raise ConnectionError("the gateway closed the connection")
        data += part
    return data


def reset(gateway, local_address, wait=5.0):
    """returns when the head unit has accepted the reset"""
    sent = False
    try:
        with socket.create_connection((gateway, HSFZ_PORT), timeout=wait, source_address=(local_address, 0)) as sock:
            sent = True      # from here on a lost connection says nothing about what arrived
            sock.sendall(frame(MESSAGE, REQUEST))
            busy, end = 0, time.monotonic() + wait
            while True:
                length, control = struct.unpack(">IH", receive(sock, 6, end))
                if length > 4096:
                    raise ConnectionError("invalid answer from the gateway")
                body = receive(sock, length, end)
                if control == ALIVE:
                    sock.sendall(frame(ALIVE_ANSWER, bytes((TESTER,))))
                    continue
                if control >= FIRST_ERROR:
                    raise Refused(f"The gateway did not take the request (code {control:02X}).")
                if control != MESSAGE or len(body) < 4 or body[0] != HEAD_UNIT:
                    continue
                uds = body[2:]
                if uds[:2] == b"\x51\x01":
                    return
                if len(uds) >= 3 and uds[0] == 0x7F and uds[1] == 0x11:
                    if uds[2] == 0x78:      # answer pending
                        end = time.monotonic() + wait
                        continue
                    if uds[2] == 0x21 and busy < 3:      # busy, ask again
                        busy += 1
                        time.sleep(0.25)
                        sock.sendall(frame(MESSAGE, REQUEST))
                        end = time.monotonic() + wait
                        continue
                    raise Refused(f"The head unit refused the reset (7F 11 {uds[2]:02X}).")
    except OSError as e:
        if sent:
            raise Unconfirmed(f"The reset was sent, but no answer came back ({e}).")
        raise Refused(f"Cannot reach the gateway {gateway} ({e}).")
