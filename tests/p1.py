import re
import statistics
import os

re_remetente = re.compile(r"\[Remetente\].*Dados:\s*(\d+).*Timestamp:\s*(\d+)")
re_receptor  = re.compile(r"\[Receptor\].*Dados:\s*(\d+)\s*\|\s*New:\s*0\s*Timestamp:\s*(\d+)")

MAX_DIFF_US = 500_000  # 500ms em microsegundos

def calcular_rtt_arquivo(filepath):
    rtts = []
    pendentes = {}

    with open(filepath, "r") as f:
        for linha in f:
            if "[Remetente]" in linha:
                m = re_remetente.search(linha)
                if m:
                    dados, ts = int(m.group(1)), int(m.group(2))
                    pendentes[dados] = ts

            elif "[Receptor]" in linha:
                m = re_receptor.search(linha)
                if m:
                    dados, ts_resp = int(m.group(1)), int(m.group(2))
                    if dados in pendentes:
                        ts_orig = pendentes.pop(dados)
                        rtt = ts_resp - ts_orig
                        if abs(rtt) <= MAX_DIFF_US:  # descarta se diferença maior que 1s
                            rtts.append((dados, ts_orig, ts_resp, rtt))

    return rtts


if __name__ == "__main__":
    pasta_logs = "logs"
    rtts_globais = []

    for filename in os.listdir(pasta_logs):
        if filename.endswith(".log"):
            filepath = os.path.join(pasta_logs, filename)
            rtts_globais.extend(calcular_rtt_arquivo(filepath))

    rtts_globais.sort(key=lambda x: x[1])

    for dados, ts_orig, ts_resp, rtt in rtts_globais:
        print(f"[RTT] Value={dados}  RTT={rtt:.3f} us (Original @ {ts_orig/1e6:.6f}, Response @ {ts_resp/1e6:.6f})")

    if rtts_globais:
        valores_rtt = [rtt for _, _, _, rtt in rtts_globais]
        media = statistics.mean(valores_rtt)
        mediana = statistics.median(valores_rtt)
        stdev = statistics.pstdev(valores_rtt)
        print()
        print(f"Measured {len(rtts_globais)} RTTs. Average= {media:.3f} us; Median = {mediana:.3f} us; Standard Deviation = {stdev:.3f} us.")
    else:
        print("Nenhum RTT encontrado.")
