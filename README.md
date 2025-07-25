# Projeto Comunicação

Este repositório contém o código e a documentação para o projeto de comunicação, que envolve a implementação de protocolos de rede e comunicação entre máquinas virtuais.

## Estrutura do Projeto

- `Makefile`: Arquivo para compilação do projeto.
- `README.md`: Este arquivo.
- `doc/`: Documentação do projeto, incluindo diagramas e observações.
    - `diagrama_classes.png`: Diagrama de classes do projeto.
    - `diagrama_rede.png`: Diagrama da arquitetura de rede.
    - `slides_entrega1.pdf`: Slides da primeira entrega do projeto.
    - `observacoes.txt`: Notas e observações adicionais.
- `include/`: Arquivos de cabeçalho (`.hpp`) para as classes e módulos.
    - `buffer.hpp`: Definição da classe para manipulação de buffers de dados.
    - `communicator.hpp`: Definição da interface do comunicador.
    - `concurrent_observer.hpp`: Observer concorrente.
    - `conditional_observer.hpp`: Observer condicional.
    - `ethernet.hpp`: Definições relacionadas ao protocolo Ethernet.
    - `engine.hpp`: Definição da interface do motor de comunicação (e.g., raw sockets).
    - `message.hpp`: Definição da estrutura de mensagens.
    - `nic.hpp`: Definição da interface da placa de rede.
    - `protocol.hpp`: Definição da interface para protocolos de comunicação.
    - `traits.hpp`: Traits para metaprogramação.
- `src/`: Arquivos de implementação (`.cpp`).
    - `buffer.cpp`: Implementação da classe `Buffer`.
    - `communicator.cpp`: Implementação do comunicador.
    - `engine_raw_socket.cpp`: Implementação do motor de comunicação via raw sockets.
    - `main.cpp`: Ponto de entrada principal da aplicação.
    - `nic.cpp`: Implementação da interface da placa de rede.
    - `protocol.cpp`: Implementação dos protocolos.
    - `utils.cpp`: Funções utilitárias.
- `test/`: Arquivos de teste e resultados.
    - `test_vm_communication.cpp`: Código para testar a comunicação entre VMs.
    - `results.txt`: Resultados dos testes.
- `scripts/`: Scripts auxiliares para setup e execução.
    - `run_vms.sh`: Script para iniciar e configurar as máquinas virtuais.
    - `setup_vlan.sh`: Script para configurar VLANs.
    - `test_broadcast.sh`: Script para testar a comunicação de broadcast.

## Compilação

Para compilar o projeto, execute o seguinte comando no diretório raiz do projeto:

```bash
make
```

## Execução

Após a compilação, o executável principal estará disponível. A forma de execução dependerá da funcionalidade implementada no `main.cpp`.

## Testes

Para executar os testes, utilize o script de teste ou o comando make apropriado:

```bash
make test
```

Os resultados serão gravados em `test/results.txt`.

## Contribuição

Para contribuir com este projeto, siga as práticas padrão de fork, branch e pull request.

## Licença

[Especificar a licença aqui, se houver]