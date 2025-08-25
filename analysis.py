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
        ts_sec, ts_usec, incl_len, orig_len = struct.unpack(
            PCAP_PACKET_HEADER_FMT, data[offset : offset + 16]
        )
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


def parse_payload(payload):
    # Our custom payload: [6B MAC][1B new_flag][4B int]
    if len(payload) < 11:
        return None
    src_mac = ":".join(f"{b:02x}" for b in payload[0:6])
    new_flag = payload[6]
    value = struct.unpack("i", payload[7:11])[0]
    return src_mac, new_flag, value


if __name__ == "__main__":
    filename = "traffic/vm_0.pcap"
    packets = read_pcap(filename)

    sent_packets = {}  # key: (value), value: timestamp of new_flag=1
    rtts = []

    for i, (ts_sec, ts_usec, pkt) in enumerate(packets):
        eth = parse_ethernet(pkt)
        if not eth:
            continue
        dst, src, eth_type, payload = eth
        timestamp = ts_sec + ts_usec / 1_000_000

        parsed = parse_payload(payload)
        if not parsed:
            continue

        mac, new_flag, value = parsed

        if new_flag == 1:
            # Store first-seen new packet
            sent_packets[value] = timestamp
        else:
            # Look for RTT
            if value in sent_packets:
                rtt = timestamp - sent_packets[value]
                rtts.append(rtt)
                print(
                    f"[RTT] Value={value}, RTT={rtt*1000:.3f} ms "
                    f"(orig at {sent_packets[value]:.6f}, reply at {timestamp:.6f})"
                )
                # Optionally remove it after match
                del sent_packets[value]

    if rtts:
        avg = sum(rtts) / len(rtts)
        print(f"\nMeasured {len(rtts)} RTTs, average = {avg*1000:.3f} ms")
    else:
        print("No RTTs found.")
