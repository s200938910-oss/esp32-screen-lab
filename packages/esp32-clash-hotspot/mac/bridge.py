#!/usr/bin/env python3
"""Forward the ESP32-C3 hotspot IPv4 packets to Clash Verge over USB CDC."""

import argparse
from collections import deque
from concurrent.futures import ThreadPoolExecutor
import errno
import fcntl
from glob import glob
import os
from pathlib import Path
import platform
import select
import socket
import struct
import subprocess
import termios
import time
import tty
import zlib


MTU = 1500
BOUNDARY, ESCAPE, ESCAPE_MASK = 0x7E, 0x7D, 0x20
IPV4, PROXY_READY, PROXY_DOWN, ACK = 1, 2, 3, 4
PROTOCOL_ID = b"C3HOTSPOT/1"
MAX_BODY = MTU + 5
GATEWAY_SUBNET = b"\xc0\xa8\x49"
DNS_IP = b"\x01\x01\x01\x01"
DNS_URL = "https://cloudflare-dns.com/dns-query"
CURL = "/usr/bin/curl"


def encode(kind, payload):
    body = bytes((kind,)) + payload
    body += struct.pack("<I", zlib.crc32(body))
    escaped = body.replace(b"\x7d", b"\x7d\x5d").replace(b"\x7e", b"\x7d\x5e")
    return b"\x7e" + escaped + b"\x7e"


class Decoder:
    def __init__(self):
        self.body = bytearray()
        self.in_frame = False
        self.escaped = False

    def feed(self, data):
        for byte in data:
            if byte == BOUNDARY:
                if self.in_frame and not self.escaped and len(self.body) >= 5:
                    claimed_crc, = struct.unpack_from("<I", self.body, len(self.body) - 4)
                    if zlib.crc32(self.body[:-4]) == claimed_crc:
                        yield self.body[0], bytes(self.body[1:-4])
                self.body.clear()
                self.in_frame = True
                self.escaped = False
            elif self.in_frame:
                if not self.escaped and byte == ESCAPE:
                    self.escaped = True
                elif len(self.body) == MAX_BODY:
                    self.in_frame = False
                else:
                    self.body.append(byte ^ ESCAPE_MASK if self.escaped else byte)
                    self.escaped = False


def valid_ipv4(packet, client_offset):
    size = len(packet)
    if not 20 <= size <= MTU or packet[0] >> 4 != 4:
        return False
    return (20 <= (packet[0] & 15) * 4 <= size and
            struct.unpack_from("!H", packet, 2)[0] == size and
            packet[client_offset:client_offset + 3] == GATEWAY_SUBNET and
            2 <= packet[client_offset + 3] <= 254)


def open_serial(path):
    fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    try:
        fcntl.ioctl(fd, termios.TIOCEXCL)
        tty.setraw(fd, termios.TCSANOW)
        attrs = termios.tcgetattr(fd)
        attrs[2] |= termios.CLOCAL | termios.CREAD
        for name in ("HUPCL", "CSTOPB", "CRTSCTS", "CCTS_OFLOW", "CRTS_IFLOW"):
            attrs[2] &= ~getattr(termios, name, 0)
        attrs[4] = attrs[5] = termios.B115200  # CDC reports a baud rate to the host.
        termios.tcsetattr(fd, termios.TCSANOW, attrs)
        termios.tcflush(fd, termios.TCIOFLUSH)
        return fd
    except BaseException:
        os.close(fd)
        raise


def socks_ready(port):
    try:
        with socket.create_connection(("127.0.0.1", port), timeout=0.4) as probe:
            probe.sendall(b"\x05\x01\x00")
            return probe.recv(1) == b"\x05" and probe.recv(1) == b"\x00"
    except OSError:
        return False


def dns_query(packet):
    # Intercept the DNS address advertised by DHCP. A SOCKS5 TCP connection
    # to a DoH resolver also works with Clash nodes that only support TCP.
    if packet[9] != socket.IPPROTO_UDP or packet[16:20] != DNS_IP:
        return None
    if struct.unpack_from("!H", packet, 6)[0] & 0x3FFF:
        return None
    header_size = (packet[0] & 15) * 4
    if len(packet) < header_size + 20:
        return None
    source_port, port, length = struct.unpack_from("!HHH", packet, header_size)
    if port != 53 or length != len(packet) - header_size:
        return None
    return packet[12:16], source_port, packet[header_size + 8:]


def internet_checksum(data):
    total = sum(struct.unpack(f"!{len(data) // 2}H", data))
    while total >> 16:
        total = (total & 0xFFFF) + (total >> 16)
    return ~total & 0xFFFF


def dns_reply(address, port, body):
    udp = struct.pack("!HHHH", 53, port, len(body) + 8, 0) + body
    # A zero UDP checksum is allowed for IPv4. The IP header checksum is mandatory.
    header = struct.pack("!BBHHHBBH4s4s", 0x45, 0, 20 + len(udp), 0, 0,
                         64, socket.IPPROTO_UDP, 0, DNS_IP, address)
    return header[:10] + struct.pack("!H", internet_checksum(header)) + header[12:] + udp


def resolve_dns(proxy_port, request):
    address, port, query = request
    command = [CURL, "--disable", "--silent", "--fail", "--max-time", "4",
               "--noproxy", "", "--socks5-hostname", f"127.0.0.1:{proxy_port}",
               "--proto", "=https", "--max-filesize", str(MTU - 28),
               "--header", "Content-Type: application/dns-message",
               "--header", "Accept: application/dns-message", "--data-binary", "@-", DNS_URL]
    try:
        result = subprocess.run(command, input=query, stdout=subprocess.PIPE, timeout=5)
    except (OSError, subprocess.TimeoutExpired):
        return None
    body = result.stdout
    if result.returncode == 0 and 12 <= len(body) <= MTU - 28 and (body[2] & 0x80):
        return dns_reply(address, port, query[:2] + body[2:])
    return None


def pump(serial, link, driver, proxy_port):
    decoder = Decoder()
    output = deque(maxlen=24)
    pending = memoryview(b"")
    control = b""
    ready = None
    next_heartbeat = 0.0
    last_ack = None
    board_acknowledged = False
    with ThreadPoolExecutor(max_workers=4) as dns_pool:
        dns_jobs = set()
        while driver.poll() is None:
            now = time.monotonic()
            if now >= next_heartbeat:
                checked = socks_ready(proxy_port)
                if checked != ready:
                    if checked:
                        print(f"Clash SOCKS5 已就绪（127.0.0.1:{proxy_port}）", flush=True)
                    else:
                        print(f"等待 Clash Verge 的混合端口（127.0.0.1:{proxy_port}）", flush=True)
                        output.clear()
                    ready = checked
                control = encode(PROXY_READY if ready else PROXY_DOWN, PROTOCOL_ID)
                next_heartbeat = now + 1
            if last_ack is not None and now - last_ack > 3.5 and board_acknowledged:
                print("ESP32 心跳超时，等待设备恢复", flush=True)
                board_acknowledged = False
                output.clear()

            finished = {job for job in dns_jobs if job.done()}
            for job in finished:
                response = job.result()
                if ready and board_acknowledged and response and len(output) < output.maxlen:
                    output.append(encode(IPV4, response))
            dns_jobs -= finished
            if not pending:
                if control:
                    pending, control = memoryview(control), b""
                elif output:
                    pending = memoryview(output.popleft())

            read, write, _ = select.select([serial, link], [serial] if pending else [], [], 0.05)
            if serial in read:
                try:
                    incoming = os.read(serial, 16384)
                except BlockingIOError:
                    incoming = None
                if incoming == b"":
                    raise OSError(errno.ENXIO, "USB disconnected")
                for kind, packet in decoder.feed(incoming or b""):
                    if kind == ACK and packet == PROTOCOL_ID:
                        last_ack = time.monotonic()
                        if not board_acknowledged:
                            print("ESP32 USB 串口已握手", flush=True)
                            board_acknowledged = True
                    elif kind == IPV4 and ready and board_acknowledged and valid_ipv4(packet, 12):
                        request = dns_query(packet)
                        if request is not None:
                            if len(dns_jobs) < 12:
                                dns_jobs.add(dns_pool.submit(resolve_dns, proxy_port, request))
                        else:
                            try:
                                link.send(packet)
                            except OSError as error:
                                if error.errno not in (errno.EAGAIN, errno.ENOBUFS):
                                    raise
            if link in read:
                reply = link.recv(MTU + 1)
                if ready and board_acknowledged and valid_ipv4(reply, 16) and len(output) < output.maxlen:
                    output.append(encode(IPV4, reply))
            if serial in write:
                try:
                    pending = pending[os.write(serial, pending):]
                except BlockingIOError:
                    pass
    raise RuntimeError(f"tun2socks 已退出（{driver.returncode}）")


def run_session(serial, executable, proxy_port):
    link, child = socket.socketpair(socket.AF_UNIX, socket.SOCK_DGRAM)
    with link, child:
        link.setblocking(False)
        command = [executable, "-device", f"fd://{child.fileno()}", "-mtu", str(MTU),
                   "-proxy", f"socks5://127.0.0.1:{proxy_port}", "-loglevel", "error"]
        driver = subprocess.Popen(command, pass_fds=(child.fileno(),))
        child.close()
        try:
            pump(serial, link, driver, proxy_port)
        finally:
            if driver.poll() is None:
                driver.terminate()
                try:
                    driver.wait(timeout=2)
                except subprocess.TimeoutExpired:
                    driver.kill()
                    driver.wait()


def main():
    parser = argparse.ArgumentParser(description="ESP32-C3 USB → Clash Verge 热点转发")
    parser.add_argument("--proxy-port", type=int, default=7897, help="Clash 混合端口（默认 7897）")
    parser.add_argument("--serial", help="指定串口（默认自动发现 /dev/cu.usbmodem*）")
    parser.add_argument("--tun2socks", type=Path, help="指定 tun2socks 程序路径")
    args = parser.parse_args()
    if not 1 <= args.proxy_port <= 65535:
        parser.error("混合端口须为 1–65535")
    executable = args.tun2socks or Path(__file__).with_name(f"tun2socks-darwin-{platform.machine()}")
    if not os.access(executable, os.X_OK):
        parser.error(f"找不到可执行文件 {executable}，请用 --tun2socks 指定 macOS 版本")

    previous_message = None
    try:
        while True:
            ports = [args.serial] if args.serial else sorted(glob("/dev/cu.usbmodem*"))
            if len(ports) == 1:
                try:
                    serial = open_serial(ports[0])
                except OSError as error:
                    message = f"等待串口 {ports[0]}（{error.strerror}）"
                else:
                    previous_message = None
                    print(f"串口已打开，等待 ESP32 固件应答（{ports[0]}）", flush=True)
                    try:
                        run_session(serial, executable.resolve(), args.proxy_port)
                    except OSError as error:
                        message = f"USB 会话中断（{error.strerror}），等待重连"
                    finally:
                        os.close(serial)
            else:
                message = "等待 Type-C 连接" if not ports else (
                    "发现多个 USB 串口，请用 --serial 指定开发板 " + "、".join(ports))
            if message != previous_message:
                print(message, flush=True)
                previous_message = message
            time.sleep(1)
    except KeyboardInterrupt:
        print("\n转发已停止")
    except RuntimeError as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
