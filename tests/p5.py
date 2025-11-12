import os
import re
import statistics

LOGS_DIR = os.path.join(os.path.dirname(__file__), "../logs")
OFFSET_RE = re.compile(r"\[SPTP Escravo\] Offset = ([\-\d]+) us")
SYNC_ADJUST_RE = re.compile(r"\[SPTP Escravo\] Relógio ajustado abruptamente")
SYNC_REQ_RE = re.compile(r"\[SPTP Escravo\] Enviando sync request broadcast.")

def analyze_log(log_path):
    offsets = []
    abrupt_sync_lines = []

    with open(log_path, "r", errors='ignore') as f:
        lines = list(f)
        # Collect offsets and abrupt syncs
        for i, line in enumerate(lines, 1):
            m_offset = OFFSET_RE.search(line)
            if m_offset:
                offsets.append((i, int(m_offset.group(1)), line.strip()))
            if SYNC_ADJUST_RE.search(line):
                abrupt_sync_lines.append(i)

    # Find the first abrupt sync adjustment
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

def collect_sync_req_offset_pairs(log_path, max_pairs=2):
    pairs = []
    with open(log_path, "r") as f:
        lines = list(f)
        for i, line in enumerate(lines):
            if SYNC_REQ_RE.search(line):
                for j in range(i+1, min(i+100, len(lines))):
                    m_offset = OFFSET_RE.search(lines[j])
                    if m_offset:
                        pairs.append((i+1, lines[i].strip(), j+1, lines[j].strip()))
                        break
            if len(pairs) >= max_pairs:
                break
    return pairs

def main():
    print("PTP Offset Analysis (per VM)\n")
    print(f"{'VM':<10} {'Avg |Offset| Before Sync (us)':>30} {'Avg |Offset| After Sync (us)':>30}")
    print("-" * 75)

    results = []
    vm_files = sorted([f for f in os.listdir(LOGS_DIR) if f.startswith("vm_") and f.endswith(".log") and f != "vm_0.log"])
    all_pairs = []
    for vm_file in vm_files:
        log_path = os.path.join(LOGS_DIR, vm_file)
        analysis = analyze_log(log_path)
        results.append((vm_file, analysis))
        # Collect up to 2 pairs per file for aggregation
        pairs = collect_sync_req_offset_pairs(log_path, max_pairs=2)
        for pair in pairs:
            all_pairs.append((vm_file,) + pair)

        before = f"{analysis['avg_abs_before']:.1f}" if analysis["avg_abs_before"] is not None else "N/A"
        after = f"{analysis['avg_abs_after']:.1f}" if analysis["avg_abs_after"] is not None else "N/A"
        print(f"{vm_file:<10} {before:>30} {after:>30}")

    print("\n\nAggregated Sync Request → Offset pairs\n")
    for idx, (vm_file, ln_sync, sync_line, ln_offset, offset_line) in enumerate(all_pairs[:5], 1):
        print(f"Pair {idx}: {vm_file}")
        print(f"  Sync Request (Line {ln_sync}): {sync_line}")
        print(f"    → Offset (Line {ln_offset}): {offset_line}")
        print()

if __name__ == "__main__":
    main()
