import os
import re
from collections import defaultdict
import sys

def parse_gmp_logs(log_directory):
    """
    Analisa todos os arquivos .log no diretório especificado para extrair
    o histórico do GMP a partir dos logs de eventos.
    """
    
    # --- Estruturas para armazenar dados ---
    leader_groups = {}               # Mapeia VM_LIDER -> ID_GRUPO
    member_initial_groups = {}       # Mapeia VM_MEMBRO -> ID_GRUPO_INICIAL
    leader_events = defaultdict(list)  # Mapeia VM_LIDER -> Lista de eventos (JOIN/LEAVE)
    
    # Mapeia VM (todas) para seu estado de grupo atual
    vm_group_state = {}
    
    # Matriz para De -> Para
    migration_matrix = defaultdict(lambda: defaultdict(int))
    vms_that_changed = set()
    all_members = set()

    # --- Regex para capturar os logs ---
    regex_init = re.compile(r'\[GMP\] (MEMBER|LEADER):(VM_\w+):INIT;GROUP=(\d)')
    regex_change = re.compile(r'\[GMP\] MEMBER:(VM_\w+):GROUP_CHANGED;NEW_GROUP=(\d)')
    regex_join = re.compile(r'\[GMP\] LEADER:(VM_\w+):MEMBER_JOINING;MEMBER=(VM_\w+)')
    regex_leave = re.compile(r'\[GMP\] LEADER:(VM_\w+):MEMBER_LEAVING;MEMBER=(VM_\w+)')

    all_log_lines = []
    
    # 1. Agrega todas as linhas de log de todos os arquivos
    for filename in os.listdir(log_directory):
        if filename.endswith(".log"):
            filepath = os.path.join(log_directory, filename)
            try:
                with open(filepath, 'r') as f:
                    # Lê linhas e remove timestamps se existirem (ex: "123456.789 [GMP]...")
                    for line in f:
                        # Encontra o início do log do GMP
                        gmp_start = line.find('[GMP]')
                        if gmp_start != -1:
                            all_log_lines.append(line[gmp_start:])
            except Exception as e:
                print(f"Aviso: Não foi possível ler {filepath}: {e}", file=sys.stderr)

    # 2. Processa as linhas em uma única passagem
    for line in all_log_lines:
        
        # 2.1 Processa INIT
        match_init = regex_init.search(line)
        if match_init:
            role = match_init.group(1)
            vm_id = match_init.group(2)
            group_id = int(match_init.group(3))
            
            vm_group_state[vm_id] = group_id  # Define o estado inicial
            if role == "MEMBER":
                member_initial_groups[vm_id] = group_id
                all_members.add(vm_id)
            elif role == "LEADER":
                leader_groups[vm_id] = group_id
            continue

        # 2.2 Processa MEMBER_CHANGE
        match_change = regex_change.search(line)
        if match_change:
            vm_id = match_change.group(1)
            new_group_id = int(match_change.group(2))
            
            # Garante que a VM tenha um estado inicial (caso o log INIT seja perdido)
            if vm_id not in vm_group_state:
                continue 
                
            from_group = vm_group_state[vm_id]
            to_group = new_group_id
            
            if from_group != to_group:
                migration_matrix[from_group][to_group] += 1
                vm_group_state[vm_id] = to_group  # Atualiza o estado
                vms_that_changed.add(vm_id)
            continue

        # 2.3 Processa LEADER_JOIN
        match_join = regex_join.search(line)
        if match_join:
            leader_vm = match_join.group(1)
            member_vm = match_join.group(2)
            leader_events[leader_vm].append(f"JOIN: {member_vm}")
            continue

        # 2.4 Processa LEADER_LEAVE
        match_leave = regex_leave.search(line)
        if match_leave:
            leader_vm = match_leave.group(1)
            member_vm = match_leave.group(2)
            leader_events[leader_vm].append(f"LEAVE: {member_vm}")
            continue

    # 3. Pós-processamento: Calcular membros Iniciais e Finais
    initial_members = defaultdict(list)
    for vm_id, group_id in member_initial_groups.items():
        for leader_vm, leader_gid in leader_groups.items():
            if leader_gid == group_id:
                initial_members[leader_vm].append(vm_id)
                break

    final_members = defaultdict(list)
    for vm_id, group_id in vm_group_state.items():
        if vm_id in leader_groups: continue # Não adiciona líderes à lista de membros
        for leader_vm, leader_gid in leader_groups.items():
            if leader_gid == group_id:
                final_members[leader_vm].append(vm_id)
                break

    # 4. Pós-processamento: Calcular estatísticas
    total_changes = sum(sum(g.values()) for g in migration_matrix.values())
    stable_vms = all_members - vms_that_changed

    stats = {
        "total_changes": total_changes,
        "changed_vms": sorted(list(vms_that_changed)),
        "stable_vms": sorted(list(stable_vms))
    }

    return leader_groups, initial_members, final_members, leader_events, migration_matrix, stats

def print_gmp_report(leader_groups, initial_members, final_members, leader_events, migration_matrix, stats):
    """
    Imprime um relatório formatado dos dados do GMP.
    """
    
    print("--- Relatório de Histórico do GMP (Reconstruído dos Logs) ---")
    print("\n" + "="*30)
    print("  Relatório dos Líderes de Grupo")
    print("="*30)

    leader_vms = sorted(leader_groups.keys())
    if not leader_vms:
        print("Nenhum dado de líder encontrado.")
    
    for vm_id in leader_vms:
        group_id = leader_groups[vm_id]
        print(f"\nLíder: {vm_id} (Grupo {group_id})")
        
        init_m = sorted(initial_members.get(vm_id, []))
        final_m = sorted(final_members.get(vm_id, []))
        events = leader_events.get(vm_id, [])

        print(f"  Membros Iniciais: [{', '.join(init_m)}]")
        print(f"  Membros Finais:   [{', '.join(final_m)}]")
        if events:
            print(f"  Log de Eventos:   [{', '.join(events)}]")
        else:
            print(f"  Log de Eventos:   []")

    print("\n" + "="*30)
    print("  Estatísticas de Migração de Grupo")
    print("="*30)
    
    print("\nEstatísticas Gerais:")
    print(f"  - Total de Trocas de Grupo: {stats['total_changes']}")
    print(f"  - VMs que mudaram: {len(stats['changed_vms'])} {stats['changed_vms']}")
    print(f"  - VMs Estáveis:    {len(stats['stable_vms'])} {stats['stable_vms']}")

    print("\nMatriz de Migração (De -> Para):")
    
    # Cabeçalho
    print("      Para: ", end="")
    for i in range(4):
        print(f"{i:^3}", end=" ")
    print("\n   De:")
    
    # Linhas
    for from_g in range(4):
        print(f"     {from_g}:     ", end="")
        for to_g in range(4):
            if from_g == to_g:
                print(f"{'-':^3}", end=" ")
            else:
                count = migration_matrix.get(from_g, {}).get(to_g, 0)
                print(f"{count:^3}", end=" ")
        print() # Nova linha
        
    print("\n--- Fim do Relatório ---")

if __name__ == "__main__":
    pasta_logs = "logs"
    
    if not os.path.isdir(pasta_logs):
        print(f"Erro: O diretório de logs '{pasta_logs}' não foi encontrado.", file=sys.stderr)
        print("Certifique-se de executar este script no diretório 'head/tests/'", file=sys.stderr)
        sys.exit(1)
        
    # Analisa os logs
    l_groups, i_members, f_members, l_events, matrix, stats = parse_gmp_logs(pasta_logs)
    
    # Imprime o relatório
    print_gmp_report(l_groups, i_members, f_members, l_events, matrix, stats)