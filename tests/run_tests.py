import subprocess
import time
import glob
import os

test_files = sorted(glob.glob("tests/p*.py"))

for test in test_files:
    print(f"\n=== The {os.path.basename(test)} test results are: ===\n")

    # run the test and capture output
    result = subprocess.run(["python3", test], capture_output=True, text=True)

    # print stdout and stderr
    if result.stdout:
        print(result.stdout.strip())
    if result.stderr:
        print("stderr:", result.stderr.strip())

    time.sleep(3)
