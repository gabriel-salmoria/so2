import os
import re

LOGS_DIR = "../logs"

def parse_stats(log_path):
    with open(log_path, "r", errors='ignore') as f:
        content = f.read()

    # Get only the last statistics block
    blocks = re.split(r"Packet Timing Statistics \(per MAC\):", content)
    if len(blocks) < 2:
        return 0, 0
    last_block = blocks[-1]
    total_correct = 0
    total_incorrect = 0

    for line in last_block.strip().splitlines():
        match = re.match(r"MAC:\s*([0-9a-fA-F:]+)\s+Correct:\s*(\d+),\s*Incorrect:\s*(\d+)", line)
        if match:
            total_correct += int(match.group(2))
            total_incorrect += int(match.group(3))
    return total_correct, total_incorrect

def main():
    logs_path = os.path.join(os.path.dirname(__file__), LOGS_DIR)
    grand_total_correct = 0
    grand_total_incorrect = 0

    for log_file in sorted(os.listdir(logs_path)):
        log_path = os.path.join(logs_path, log_file)
        correct, incorrect = parse_stats(log_path)
        total = correct + incorrect
        hit_rate = (correct / total * 100) if total > 0 else 0
        print(f"{log_file} -> Correct: {correct}, Incorrect: {incorrect}, Hit rate: {hit_rate:.2f}%")
        grand_total_correct += correct
        grand_total_incorrect += incorrect

    grand_total = grand_total_correct + grand_total_incorrect
    grand_hit_rate = (grand_total_correct / grand_total * 100) if grand_total > 0 else 0
    print(f"\nOverall -> Correct: {grand_total_correct}, Incorrect: {grand_total_incorrect}, Hit rate: {grand_hit_rate:.2f}%")

if __name__ == "__main__":
    main()
