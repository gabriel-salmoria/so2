import re

log_file = "logs/vm_0.log"  # change to your log file path

pattern = re.compile(r".*Timestamp: (\d+)")

# store latest timestamps per sensor
timestamps = {
    'SpeedSensor': None,
    'AccelerationSensor': None
}

with open(log_file) as f:
    for line in f:
        if "SpeedSensor" in line:
            match = pattern.search(line)
            if match:
                timestamps['SpeedSensor'] = int(match.group(1))

        elif "AccelerationSensor" in line:
            match = pattern.search(line)
            if match:
                timestamps['AccelerationSensor'] = int(match.group(1))

        elif "Brake" in line:
            match = pattern.search(line)
            if match and timestamps['SpeedSensor'] is not None:
                ts_actuator = int(match.group(1))
                diff = ts_actuator - timestamps['SpeedSensor']
                print(f"SpeedSensor → Brake delay: {diff} ms")
                timestamps['SpeedSensor'] = None  # reset after match

        elif "Acelerador" in line:
            match = pattern.search(line)
            if match and timestamps['AccelerationSensor'] is not None:
                ts_actuator = int(match.group(1))
                diff = ts_actuator - timestamps['AccelerationSensor']
                print(f"AccelerationSensor → Acelerador delay: {diff} ms")
                timestamps['AccelerationSensor'] = None  # reset after match
