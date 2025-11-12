import re
import glob
import statistics

log_files = glob.glob("logs/vm*.log")  # all vm*.log in logs/

pattern = re.compile(r".*Timestamp: (\d+)")

# store all delays
delays = {
    'AccelerationSensor → Acelerador': []
}

for file in log_files:
    timestamps = {'SpeedSensor': None, 'AccelerationSensor': None}

    with open(file, errors='ignore') as f:
        for line in f:
            if "AccelerationSensor" in line:
                match = pattern.search(line)
                if match:
                    timestamps['AccelerationSensor'] = int(match.group(1))

            elif "Acelerador" in line:
                match = pattern.search(line)
                if match and timestamps['AccelerationSensor'] is not None:
                    diff = int(match.group(1)) - timestamps['AccelerationSensor']
                    delays['AccelerationSensor → Acelerador'].append(diff)
                    timestamps['AccelerationSensor'] = None

# compute median and standard deviation
for key, vals in delays.items():
    if vals:
        median_val = statistics.median(vals)
        std_dev = statistics.stdev(vals) if len(vals) > 1 else 0
        average_val = statistics.mean(vals)
        print(f"{key}: Mean = {average_val:.2f} us, Median = {median_val:.2f} us, Standard Deviation = {std_dev:.2f} us")
    else:
        print(f"{key}: no data found")
