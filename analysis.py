import struct

PCAP_GLOBAL_HEADER_FMT = "IHHIIII"
PCAP_PACKET_HEADER_FMT = "IIII"


def read_pcap(filename):
    with open(filename, "rb") as f:
        content = f.read()

    global_header_size = 24
    data = content[global_header_size:]
    offset = 0
    packets = []

    while offset + 16 <= len(data):
        ph = struct.unpack(PCAP_PACKET_HEADER_FMT, data[offset : offset + 16])
        ts_sec, ts_usec, incl_len, orig_len = ph
        packet_data = data[offset + 16 : offset + 16 + incl_len]
        packets.append((ts_sec, ts_usec, packet_data))
        offset += 16 + incl_len

    return packets


def parse_ethernet(packet):
    if len(packet) < 14:
        return None
    dst_mac = ":".join(f"{b:02x}" for b in packet[0:6])
    src_mac = ":".join(f"{b:02x}" for b in packet[6:12])
    eth_type = struct.unpack("!H", packet[12:14])[0]
    payload = packet[14:]
    return dst_mac, src_mac, eth_type, payload


def is_useful_packet(dst_mac, eth_type):
    if dst_mac.lower().startswith("33:33"):
        return False
    return True


if __name__ == "__main__":
    filename = "traffic/vm_0.pcap"
    packets = read_pcap(filename)
    useful_count = 0

    for i, (ts_sec, ts_usec, pkt) in enumerate(packets):
        eth = parse_ethernet(pkt)
        if eth:
            dst, src, eth_type, payload = eth
            if not is_useful_packet(dst, eth_type):
                continue
            timestamp = ts_sec + ts_usec / 1_000_000
            print(
                f"[{i}] {timestamp:.6f}s | {src} -> {dst}, type: {hex(eth_type)}, payload bytes: {len(payload)}"
            )

    print(f"Total pacotes úteis: {useful_count}")
