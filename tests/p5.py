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
    try:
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
    except Exception as e:
        print(f"Error processing {log_path}: {e}")
    return pairs

def main():
    print("PTP Offset Analysis (per VM)\n")
    # Header is now aligned for the indented data rows
    print(f"{'VM':<12} {'Avg |Offset| Before Sync (us)':>30} {'Avg |Offset| After Sync (us)':>30}")
    print("-" * 77)

    results = []
    
    # Get all VM log files
    vm_files_list = [f for f in os.listdir(LOGS_DIR) if f.startswith("vm_") and f.endswith(".log")]
    
    # Sort the list numerically using the key
    try:
        vm_files = sorted(vm_files_list, key=lambda s: int(s.split('_')[-1].split('.')[0]))
    except ValueError:
        print("Error: Could not parse VM numbers for sorting. Files may be named incorrectly.")
        print("Found files:", vm_files_list)
        return

    all_pairs = []
    for vm_file in vm_files:
        log_path = os.path.join(LOGS_DIR, vm_file)
        
        # We still analyze every file to get complete data for the second report
        analysis = analyze_log(log_path)
        results.append((vm_file, analysis))
        
        # We also collect pairs from every file
        pairs = collect_sync_req_offset_pairs(log_path, max_pairs=2)
        for pair in pairs:
            all_pairs.append((vm_file,) + pair)

        # --- This is the new logic for printing ---
        try:
            # Extract the VM number to decide if it's a leader
            vm_number_str = vm_file.split('_')[-1].split('.')[0]
            vm_number = int(vm_number_str)
        except (ValueError, IndexError):
            print(f"Skipping malformed file name: {vm_file}")
            continue

        # Check if the VM number is a multiple of 3 (0, 3, 6, 9)
        if vm_number % 3 == 0:
            # It's a leader. Print the group header.
            group_number = (vm_number // 3) + 1
            if vm_number != 0:
                print()  # Add a blank line between groups
            print(f"Group {group_number} (Leader VM_{vm_number})")
        else:
            # It's a "worker" VM. Print its data, indented.
            before = f"{analysis['avg_abs_before']:.1f}" if analysis["avg_abs_before"] is not None else "N/A"
            after = f"{analysis['avg_abs_after']:.1f}" if analysis["avg_abs_after"] is not None else "N/A"
            print(f"  {vm_file:<10} {before:>30} {after:>30}")

    print("\n\nAggregated Sync Request → Offset pairs\n")
    for idx, (vm_file, ln_sync, sync_line, ln_offset, offset_line) in enumerate(all_pairs[:5], 1):
        print(f"Pair {idx}: {vm_file}")
        print(f"  Sync Request (Line {ln_sync}): {sync_line}")
        print(f"    → Offset (Line {ln_offset}): {offset_line}")
        print()

if __name__ == "__main__":
    main()