# Projeto - Sistemas Operacionais 2

Repositório para o desenvolvimento do projeto de Sistemas Operacionais 2. O projeto envolve o desenvolvimento de um simulador de um sistema de veículos autônomos, com foco na API de comunicação de alta performance.

## Estrutura do Projeto


- `project/`: Código fonte do projeto.
    - `include/api`: Headers (`.hpp`) com definições de interfaces e classes da biblioteca.
    - `src/api/`: Código principal da API desenvolvida.
    - `src/components/`: Código dos componentes que serão executadas nas vms (Atualmente, apenas ECU é importante)


- `logs/`: Diretório para onde as VMs enviam os seus outputs.
- `traffic/`: Diretório para onde as VMs enviam o seu tráfico de ethernet.

- `scripts/`: Scripts auxiliares para configuração e execução do ambiente de máquinas virtuais.

- `analysis.py`: Script em python que faz a análise dos pacotes
- `project.config`: Arquivo de configuração que define as constantes usadas nos scripts.


## Compilação

Para compilar, executar as máquinas virtuais e testar o código, execute no diretório raiz:

```bash
make
```

## Setup do projeto (Não necessário para os testes, apenas desenvolvimento)

Para extrair, configurar e compilar o kernel e o busybox, execute no diretório raiz:


```bash
scripts/setup
```
