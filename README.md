# Projeto Comunicação

Este repositório contém o código e a documentação para o projeto de uma biblioteca de comunicação confiável e segura para sistemas autônomos críticos, com foco em cenários de veículos autônomos. O desenvolvimento é realizado em C++ para plataformas POSIX.

## Visão Geral do Projeto

O projeto visa modelar sistemas autônomos (como veículos) como máquinas virtuais QEMU e seus componentes (e.g., sensores, ECUs) como processos POSIX. A comunicação entre esses agentes se dá por meio de uma API unificada, utilizando diferentes mecanismos de transporte:

*   **Comunicação entre Sistemas Autônomos (VMs)**: Realizada com **raw sockets** para a transferência de frames Ethernet (sem IP). Todas as mensagens de enlace são enviadas em broadcast (endereço destino FF:FF:FF:FF:FF:FF).
*   **Comunicação entre Componentes de um mesmo Sistema Autônomo (Processos na mesma VM)**: Implementada utilizando **memória compartilhada** em um modelo Produtor X Consumidor, com base em IPCs System V (`shmget`, `semget`).

Eventos assíncronos, como a recepção de mensagens, são tratados seguindo o padrão de projeto **Observer X Observed**, garantindo propagação imediata dos eventos do kernel para a pilha de protocolos.

## Estrutura do Projeto

*   `Makefile`: Gerencia o processo de compilação do projeto.
*   `README.md`: Este arquivo.
*   `doc/`: Contém a documentação detalhada do projeto, incluindo:
    *   `project.md`: Proposta de projeto e especificação da API.
    *   `phases.md`: Descrição das fases de desenvolvimento.
    *   Outros diagramas e observações.
*   `include/`: Arquivos de cabeçalho (`.hpp`) com definições de interfaces e classes da biblioteca.
*   `src/`: Contém os arquivos de implementação (`.cpp`):
    *   `src/app/`: Código principal para as aplicações (ex: processos de VMs e sensores).
    *   `src/lib/`: Implementações de módulos centrais como `engine` e `nic`.
    *   `src/tests/`: Código fonte para os testes.
*   `test/`: Contém scripts e resultados dos testes.
*   `scripts/`: Scripts auxiliares para configuração e execução do ambiente de máquinas virtuais.

## Compilação

Para compilar o projeto, execute o seguinte comando no diretório raiz:

```bash
make
```

## Execução

Após a compilação, o executável principal estará disponível em `bin/so2_project`. A forma de execução dependerá da funcionalidade implementada no `src/main.cpp` e nos arquivos de aplicação em `src/app/`.

## Testes

Para executar os testes do projeto, utilize o comando:

```bash
make test
```

Os resultados serão gravados em `test/results.txt`.
