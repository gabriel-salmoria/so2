import re
import os
import glob
import statistics

log_files_list = glob.glob("logs/vm*.log")  # all vm*.log in logs/

# Ordena a lista de arquivos numericamente
try:
    log_files = sorted(
        log_files_list,
        # Extrai o número da VM do nome do arquivo (ex: vm_10.log -> 10)
        key=lambda path: int(os.path.basename(path).split('_')[-1].split('.')[0])
    )
except ValueError:
    print("Erro: Não foi possível fazer parse dos números das VMs para ordenar.")
    print("Arquivos encontrados:", log_files_list)
    log_files = [] # Evita falha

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
