import subprocess
import time
import glob
import os

test_files = sorted(glob.glob("tests/p*.py"))
titles = {
    'p1.py': 'Inter-VM messages',
    'p2.py': 'Inter-component (Intra-VM) messages',
    'p4.py': 'Interest and periodic responses',
    'p5.py': 'Time synchronization messages',
    'p6.py': 'Group Membership Protocol (GMP) messages',
}

for test in test_files:
    print(f"\n=== {titles[os.path.basename(test)]} results are: ===\n")

    # run the test and capture output
    result = subprocess.run(["python3", test], capture_output=True, text=True)

    # print stdout and stderr
    if result.stdout:
        print(result.stdout.strip())
    if result.stderr:
        print("stderr:", result.stderr.strip())

    time.sleep(3)
