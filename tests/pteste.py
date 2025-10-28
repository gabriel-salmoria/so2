#!/usr/bin/env python3
import os
import re
import argparse
from collections import Counter, defaultdict

# Regex para capturar linhas [Receptor] e extrair o valor de Dados
re_receptor = re.compile(r'\[Receptor\].*?Dados:\s*(\d+)', re.IGNORECASE)

def analyze_log_file(path):
    """
    Retorna um Counter com contagem de ocorrências por 'Dados' para o arquivo dado.
    """
    counter = Counter()
    try:
        with open(path, 'r', encoding='utf-8', errors='ignore') as f:
            for ln, line in enumerate(f, start=1):
                m = re_receptor.search(line)
                if m:
                    dados = m.group(1)
                    counter[dados] += 1
    except Exception as e:
        print(f"Erro lendo {path}: {e}")
    return counter

def main(check_id=None, logs_dir=None):
    results = {}  # fname -> Counter
    for fname in sorted(os.listdir(logs_dir)):
        if not (fname.startswith("vm_") and fname.endswith(".log")):
            continue
        fpath = os.path.join(logs_dir, fname)
        cnt = analyze_log_file(fpath)
        results[fname] = cnt

    # Para cada arquivo, relatório
    for fname, cnt in results.items():
        total_ids = len(cnt)
        exactly4 = sum(1 for v in cnt.values() if v == 4)
        percent4 = (exactly4 / total_ids * 100) if total_ids > 0 else 0.0
        print(f"\n=== Arquivo: {fname} ===")
        print(f"Total 'Dados' distintos: {total_ids}")
        print(f"'Dados' com exatamente 4 ocorrências: {exactly4} ({percent4:.2f}%)")

        # Se foi pedido um ID específico
        if check_id is not None:
            count_for_id = cnt.get(check_id, 0)
            status = "OK (4x)" if count_for_id == 4 else "WRONG"
            print(f"Checando ID {check_id}: {count_for_id} ocorrência(s) -> {status}")
            # Mostrar exemplos se erro (pode-se aprimorar para printar linhas)
            if count_for_id != 4:
                print("  -> Esse ID não tem 4 ocorrências neste arquivo.")
            continue

        # Listar os que não têm 4 ocorrências (ordenado por contagem decrescente)
        bad = [(did, c) for did, c in sorted(cnt.items(), key=lambda x: (-x[1], int(x[0]))) if c != 4]
        if bad:
            print("IDs com ocorrências != 4 (ID : contagem):")
            for did, c in bad:
                print(f"  {did} : {c}")
        else:
            print("Todos os 'Dados' neste arquivo têm exatamente 4 ocorrências. ✅")

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Verifica ocorrências [Receptor] por 'Dados' em cada vm_*.log")
    parser.add_argument("--id", dest="check_id", help="Verificar apenas este valor de Dados (ex: 691535)", default=None)
    parser.add_argument("--logs", dest="logs_dir", help="Caminho para o diretório logs (opcional). Se omitido, usa ../logs relativo ao script.", default=None)
    args = parser.parse_args()

    # Monta caminho padrão igual aos seus outros scripts
    if args.logs_dir:
        logs_dir = args.logs_dir
    else:
        script_path = os.path.realpath(__file__)
        script_dir = os.path.dirname(script_path)
        project_root = os.path.dirname(script_dir)
        logs_dir = os.path.join(project_root, "logs")

    if not os.path.isdir(logs_dir):
        print(f"Erro: diretório 'logs' não encontrado em {logs_dir}")
        raise SystemExit(1)

    main(check_id=args.check_id, logs_dir=logs_dir)
