import os
import re
import statistics
from collections import defaultdict

LOGS_DIR = os.path.join(os.path.dirname(__file__), "../logs")
OFFSET_RE = re.compile(r"\[SPTP Escravo\] Offset = ([\-\d]+) us")
SYNC_ADJUST_RE = re.compile(r"\[SPTP Escravo\] Relógio ajustado abruptamente")
SYNC_REQ_RE = re.compile(r"\[SPTP Escravo\] Enviando sync request broadcast.")

def analyze_log(log_path):
    """
    Calcula as médias de offset absoluto antes e depois do primeiro
    ajuste abrupto.
    """
    offsets = []
    abrupt_sync_lines = []

    try:
        with open(log_path, "r", errors='ignore') as f:
            lines = list(f)
            # Coleta offsets e ajustes abruptos
            for i, line in enumerate(lines, 1):
                m_offset = OFFSET_RE.search(line)
                if m_offset:
                    offsets.append((i, int(m_offset.group(1)), line.strip()))
                if SYNC_ADJUST_RE.search(line):
                    abrupt_sync_lines.append(i)
    except Exception as e:
        print(f"Aviso: Não foi possível ler {log_path}: {e}")
        return {"avg_abs_before": None, "avg_abs_after": None}

    # Encontra o primeiro ajuste abrupto
    if abrupt_sync_lines:
        first_sync_line = abrupt_sync_lines[0]
        offsets_before = [val for (ln, val, _) in offsets if ln < first_sync_line]
        offsets_after = [val for (ln, val, _) in offsets if ln > first_sync_line]
    else:
        offsets_before = [val for (_, val, _) in offsets]
        offsets_after = []

    avg_abs_before = statistics.mean([abs(x) for x in offsets_before]) if offsets_before else None
    avg_abs_after = statistics.mean([abs(x) for x in offsets_after]) if offsets_after else None

    return {
        "avg_abs_before": avg_abs_before,
        "avg_abs_after": avg_abs_after,
    }

def collect_resync_offsets(log_path):
    """
    Coleta o PRIMEIRO valor de offset que aparece APÓS cada
    "sync request broadcast".
    Retorna uma lista desses valores de offset.
    """
    resync_offsets = []
    try:
        with open(log_path, "r", errors='ignore') as f:
            lines = list(f)
            for i, line in enumerate(lines):
                if SYNC_REQ_RE.search(line):
                    # Procura pelo próximo offset nas 100 linhas seguintes
                    for j in range(i + 1, min(i + 100, len(lines))):
                        m_offset = OFFSET_RE.search(lines[j])
                        if m_offset:
                            offset_value = int(m_offset.group(1))
                            resync_offsets.append(offset_value)
                            break # Só nos importa o primeiro offset
    except Exception as e:
        print(f"Aviso: Não foi possível processar {log_path}: {e}")
    return resync_offsets

def main():
    print ("\nPart 1 & 2: |Offsets| before and after PTP sync (us)\n")
    print(f"{'   VM':<12} {'  Avg Before Sync':>30} {'  Avg After Sync':>30}")
    print("-" * 77)

    results = []
    
    vm_files_list = [f for f in os.listdir(LOGS_DIR) if f.startswith("vm_") and f.endswith(".log")]
    
    try:
        vm_files = sorted(vm_files_list, key=lambda s: int(s.split('_')[-1].split('.')[0]))
    except ValueError:
        print("Erro: Não foi possível fazer parse dos números das VMs para ordenar.")
        print("Arquivos encontrados:", vm_files_list)
        return

    # --- Estruturas para o novo relatório ---
    requests_per_vm = defaultdict(int)
    all_resync_offsets = []
    # --- Fim das novas estruturas ---

    for vm_file in vm_files:
        log_path = os.path.join(LOGS_DIR, vm_file)
        
        analysis = analyze_log(log_path)
        results.append((vm_file, analysis))
        
        try:
            vm_number_str = vm_file.split('_')[-1].split('.')[0]
            vm_number = int(vm_number_str)
        except (ValueError, IndexError):
            print(f"Ignorando arquivo com nome mal formatado: {vm_file}")
            continue

        # Lógica de impressão do Relatório 1 (agrupado)
        if vm_number % 3 == 0:
            group_number = (vm_number // 3) # Grupos 0, 1, 2, 3
            if vm_number != 0:
                print()  
            print(f"Group {group_number} (Leader VM_{vm_number})")
        else:
            # É um escravo, coleta dados para o Relatório 2
            offsets_list = collect_resync_offsets(log_path)
            if offsets_list:
                requests_per_vm[vm_file] = len(offsets_list)
                all_resync_offsets.extend(offsets_list)
            
            # Imprime os dados do Relatório 1
            before = f"{analysis['avg_abs_before']:.1f}" if analysis["avg_abs_before"] is not None else "N/A"
            after = f"{analysis['avg_abs_after']:.1f}" if analysis["avg_abs_after"] is not None else "N/A"
            print(f"  {vm_file:<10} {before:>30} {after:>30}")

    # --- Impressão do Novo Relatório 2 ---
    print("\nPart 3: Slave requests for sync during master silence:\n")

    print("Total Requests sent (per Slave):")
    if not requests_per_vm:
        print("  No request was sent.")
    else:
        # Ordena o dicionário numericamente pela chave (nome do arquivo)
        sorted_requests = sorted(
            requests_per_vm.items(),
            key=lambda item: int(item[0].split('_')[-1].split('.')[0])
        )
        
        for vm_file, count in sorted_requests:
            print(f"  - {vm_file:<10}: {count} requests")

    print("\nOffset magnitude when sync request is issued by slave:")
    
    if not all_resync_offsets:
        print("\n  Nenhuma resposta às requisições de sincronia foi encontrada.")
    else:
        # Calcula estatísticas sobre os valores absolutos
        abs_offsets = [abs(x) for x in all_resync_offsets]
        
        print(f"  Total responses analyzed: {len(abs_offsets)}")
        print(f"  - Avg |Offset| in Resync:  {statistics.mean(abs_offsets):.1f} us")
        print(f"  - Max |Offset| in Resync:  {max(abs_offsets)} us")
        print(f"  - Min |Offset| in Resync:  {min(abs_offsets)} us")


if __name__ == "__main__":
    main()