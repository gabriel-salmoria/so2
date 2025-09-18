import struct
import math

# Constantes para formatos de ficheiro PCAP
PCAP_GLOBAL_HEADER_FMT = "IHHIIII"
PCAP_PACKET_HEADER_FMT = "IIII"

# Constante para o EtherType do seu protocolo
RT_CSVP_ETHER_TYPE = 0x88B6 # 34998 in decimal

def read_pcap(filename):
    """Lê um ficheiro .pcap e extrai os pacotes de rede."""
    try:
        with open(filename, "rb") as f:
            content = f.read()
    except FileNotFoundError:
        print(f"Erro: O ficheiro '{filename}' não foi encontrado.")
        return []

    global_header_size = 24
    if len(content) < global_header_size:
        return []

    data = content[global_header_size:]
    offset = 0
    packets = []

    while offset + 16 <= len(data):
        # Desempacota o cabeçalho de cada pacote
        ts_sec, ts_usec, incl_len, orig_len = struct.unpack(
            PCAP_PACKET_HEADER_FMT, data[offset : offset + 16]
        )
        # Extrai os dados do pacote
        packet_data = data[offset + 16 : offset + 16 + incl_len]
        packets.append((ts_sec, ts_usec, packet_data))
        offset += 16 + incl_len

    return packets


def parse_ethernet(packet):
    """Analisa o cabeçalho Ethernet de um pacote."""
    if len(packet) < 14:
        return None, None, None, None
    dst_mac = ":".join(f"{b:02x}" for b in packet[0:6])
    src_mac = ":".join(f"{b:02x}" for b in packet[6:12])
    eth_type = struct.unpack("!H", packet[12:14])[0]
    payload = packet[14:]
    return dst_mac, src_mac, eth_type, payload

def parse_rt_csvp(ethernet_payload):
    """
    Analisa o cabeçalho do nosso protocolo RT_CSVP.
    Este cabeçalho contém as portas.
    """
    if len(ethernet_payload) < 4:
        return None, None, None
    # O '!H' significa Big-Endian (ordem de rede) para um unsigned short (2 bytes)
    src_port, dest_port = struct.unpack("!HH", ethernet_payload[0:4])
    app_payload = ethernet_payload[4:] # O resto é o payload da aplicação
    return src_port, dest_port, app_payload

def parse_app_packet(app_payload):
    """
    Analisa o payload final da aplicação (AppPacket).
    """
    # Payload: [6B MAC][1B new_flag][4B int]
    if len(app_payload) < 11:
        return None, None, None
    sender_mac = ":".join(f"{b:02x}" for b in app_payload[0:6])
    new_flag = app_payload[6]
    # O 'i' significa um inteiro de 4 bytes, na ordem de bytes nativa do sistema
    value = struct.unpack("i", app_payload[7:11])[0]
    return sender_mac, new_flag, value


if __name__ == "__main__":
    filename = "traffic/vm_0.pcap"
    pcap_packets = read_pcap(filename)

    if not pcap_packets:
        exit()

    sent_packets = {}  # chave: (valor), valor: timestamp do pacote original
    rtts = []

    for ts_sec, ts_usec, packet_data in pcap_packets:
        # 1. Analisar a camada Ethernet
        eth_dst, eth_src, eth_type, eth_payload = parse_ethernet(packet_data)
        if not eth_payload or eth_type != RT_CSVP_ETHER_TYPE:
            continue

        # 2. Analisar a camada do nosso protocolo (RT_CSVP)
        src_port, dest_port, app_payload = parse_rt_csvp(eth_payload)
        if not app_payload:
            continue

        # 3. Analisar o pacote da aplicação
        app_sender_mac, new_flag, value = parse_app_packet(app_payload)
        if value is None:
            continue

        # A lógica de cálculo do RTT permanece a mesma
        timestamp = ts_sec + ts_usec / 1_000_000

        # Nós só queremos medir o RTT de pacotes que não foram enviados por esta VM
        if eth_src == "52:54:00:12:34:00": # Substitua pelo MAC da VM que está a analisar
             continue

        if new_flag == 1:
            # Armazena o timestamp do primeiro pacote "novo" que vemos para um certo valor
            if value not in sent_packets:
                 sent_packets[value] = timestamp
        else: # new_flag == 0 (é uma retransmissão/resposta)
            # Se já vimos o pacote original, calculamos o RTT
            if value in sent_packets:
                rtt = timestamp - sent_packets[value]
                rtts.append(rtt)
                print(
                    f"[RTT] Value={value:<5} RTT={rtt*1000000:6.3f} us "
                    f"(Original @ {sent_packets[value]:.6f}, Response @ {timestamp:.6f})"
                )
                # Remove o valor para não o processar novamente
                del sent_packets[value]

    if rtts:
        n = len(rtts)
        avg = sum(rtts) / n

        # 1. Calcula a variância: a média das diferenças quadradas da média
        variance = sum([(x - avg) ** 2 for x in rtts]) / n

        # 2. O desvio padrão é a raiz quadrada da variância
        std_dev = math.sqrt(variance)

        median = sorted(rtts)[n // 2] if n % 2 == 1 else \
                 (sorted(rtts)[n // 2 - 1] + sorted(rtts)[n // 2]) / 2

        print(f"\nMeasured {n} RTTs.", end=" ")
        print(f"Average= {avg*1000000:.3f} us", end="; ")
        print(f"Median = {median*1000000:.3f} us", end="; ")
        print(f"Standard Deviation = {std_dev*1000000:.3f} us.")
    else:
        print("\nRTTs mot found.")
