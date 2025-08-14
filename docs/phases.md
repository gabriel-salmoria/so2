
## 1. Preparação do Cenário de Comunicação entre Sistemas Autônomos

Nesta etapa, uma versão minimalista da API deve ser implementada para suportar a modelagem
do cenário de comunicação entre sistemas autônomos que sustentará as demais etapas. A comunicação
entre sistemas autônomos, ou seja, entre as VMs que abstraem veículos, pode ser feita com **raw sockets**
para a transferência de frames Ethernet (sem IP) através da classe **Engine** referenciada na especificação
da API. O requisito de propagação imediata de mensagens **não precisa** ser considerado nesta etapa e
implementações de módulos de kernel não devem ser considerados. Os testes devem modelar ao menos
5 veículos implementados como VMs QEMU e cujos componentes (e.g. sensores, powertrain, ECUs)
devem ser implementados como processos POSIX. As VMs devem se comunicar via uma rede virtual
privada.

**Mensagens**

Nesta etapa, as mensagens são um simples array de bytes encapsulados em um frame Ethernet
como payload:
M = {.*}

**Identificadores**

A plena identificação dos atores da comunicação é fundamental para o correto funcionamento da
biblioteca sendo desenvolvida e pode ser feita de muitas formas diferentes. Os endereços na classe NIC
(i.e. NIC::Address) são endereços Ethernet (a.k.a. MAC Address), e podem ser utilizados para identificar
as VMs, mas é importante lembrar que uma mesma máquina, com mais de uma placa de rede, terá mais
de um desses endereços. Além disso, é importante ter-se em mente que os requisitos do projeto exigem
que o endereço destino na camada de enlace seja o de broadcast (FF:FF:FF:FF:FF:FF).

## 2. Comunicação entre Sistemas Autônomos (e.g. Veículos)

Nesta etapa, a API deve ser implementada para suportar a comunicação entre sistemas
autônomos, ou seja, entre as VMs que abstraem veículos, usando **raw sockets** para a transferência de
frames Ethernet (sem IP). O principal ponto de interesse da etapa é a classe **Engine** referenciada na
especificação da API e a programação imediata dos eventos de recepção de pacotes Ethernet pelo kernel
para a pilha de protocolos.

**Mensagens**

Nesta etapa, as mensagens são um simples array de bytes encapsulados em um frame Ethernet
como payload:
M = {.*}

**Identificadores**

A plena identificação dos atores da comunicação é fundamental para o correto funcionamento da
biblioteca sendo desenvolvida e pode ser feita de muitas formas diferentes. Os endereços na classe NIC
(i.e. NIC::Address) são endereços Ethernet (a.k.a. MAC Address), e podem ser utilizados para identificar
as VMs, mas é importante lembrar que uma mesma máquina, com mais de uma placa de rede, terá mais
de um desses endereços. Além disso, é importante ter-se em mente que os requisitos do projeto exigem
que o endereço destino na camada de enlace seja o de broadcast (FF:FF:FF:FF:FF:FF).

## 3. Comunicação entre Componentes de um mesmo Sistema Autônomo

Nesta etapa, a API implementada na etapa anterior para a comunicação entre sistemas autônomos
deve ser estendida para suportar a comunicação entre os componentes de um mesmo sistema, ou seja,
entre processos rodando em uma mesma VM. Toda a diferenciação deve ser confinada à classe **Engine**
referenciada na especificação da API, sendo que esta segunda Engine deve ser implementada usando
**memória compartilhada** em um modelo Produtor X Consumidor no contexto de **IPCs System V** (i.e.
_shmget_ e _semget_ ).


**Identificadores**

Os endereços da classe Protocol (i.e. Protocol::Address) permitem a multiplexação das NICs para
suportar múltiplas sessões do protocolo e devem ser únicos neste sentido. Utilizar-se diretamente
NIC::Address como Protocol::Physical_Address e os PIDs dos processos como Protocol::Port é tentador,
pois a combinação gera números globalmente únicos e tem um regra de formação clara e de baixíssimo
custo computacional. Entretanto, como uma VM poderia saber o PID de um processo rodando em outra
VM para a comunicação entre sistemas?
A classe Communicator não usa endereçamento explícito, relegando qualquer forma de
identificação de origem e destino das mensagens às próprias mensagens ou às outras entidades na pilha
de comunicação. Todavia, como será visto na etapa 3, o recebedor de uma mensagem deve conseguir
identificar as entidades necessárias para respondê-la.

**Mensagens**

Nesta etapa, as mensagens, além do array de bytes, agora denominado payload, devem incluir, ao
menos, informações sobre a origem da mesma, de forma que possa ser respondida:
M = {origin, payload}

## 4. Time-Triggered Publish-Subscribe Messages

Os agentes da comunicação, sejam componentes de um sistema autônomo, sejam sistemas
autônomos se comunicando entre si, interagem através de mensagens de **Interesse** e de **Resposta** em
um modelo similar ao publish-subscribe, mas sem publicações explícitas. Quando um agente quer um
dado, ele envia uma mensagem de Interesse (todas as mensagens são enviadas em broadcast) que
designa inequivocamente o tipo do dado no qual ele tem interesse. Os agentes que recebem a mensagem
de Interesse e que são capazes de produzir dados daquele tipo, enviam, periodicamente, mensagens de
Resposta. Desta forma, cada mensagem deve carregar um código capaz de identificar sua natureza. Isto
pode ser alcançado através dos códigos dos Transducer Electronic Data Sheet (TEDS) da norma IEEE
1451. Além disso, cada mensagem de Interesse deve especificar o período no qual os agentes devem
enviar respostas e cada agente pertinente deve gerenciar o intervalo de forma correspondente. A
comunicação orientada por eventos não está prevista para este projeto. Nesta etapa, a sincronização
temporal das máquinas envolvidas na comunicação pode ser presumida.
As mensagens de interesse, portanto, devem ter a seguinte estrutura:
I = {origin, type, period} // period in _us_ from now
Enquanto as de resposta:
R = {origin, type, value}

## 5. Sincronização Temporal

As mensagens (classe Message na API) devem ser etiquetadas com um _timestamp_ na origem. Os
sistemas autônomos devem sincronizar seus relógios com uma precisão que permita a inequívoca
identificação das mensagens através do endereço de origem em combinação com os timestamps (um
mesmo agente não pode enviar duas mensagens ao mesmo tempo na percepção de toda a rede).
Os componentes de um mesmo sistema autônomo compartilham a percepção do tempo e
concordam com exatidão sobre o tempo transcorrido desde um etiquetamento local (i.e. todos os
processos têm acesso ao tempo do etiquetador).
Já a sincronização dos relógios dos sistemas autônomos pode ser feita através de uma
implementação simplificada do Precision Time Protocol (IEEE 1588). A escolha de qual dos agentes
proverá a base para tal sincronização pode ser, neste momento, arbitrária. Pode inclusive ser feita por um
agente específico para tal propósito (e.g. uma RSU no contexto de sistemas inteligentes de transporte ou
uma base station no contexto de comunicação móvel celular).

**Mensagens**

Nesta etapa, as mensagens seguem o seguinte formato:
I = {origin, timestamp, type, period}
R = {origin, timestamp, type, value}
PTP = {origin, timestamp, type}

## 6. Comunicação Segura em Grupos

Cada mensagem, tanto de interesse quanto de resposta, devem agora ser enriquecidas com um
_Message Authentication Code_ (MAC) de forma que sua autenticidade e integridade possam ser verificadas
pelo agente parceiro da comunicação. **A criptografia do algoritmo que gerará o MAC não é relevante
para este projeto** e, em último caso, pode ser um simples XOR. Mensagens que falham a verificação do
MAC são simplesmente descartadas.
Grupos de sistemas autônomos são formados dinamicamente para efeitos de comunicação no
contexto deste projeto, por exemplo, considerando-se a localização geográfica. Cada grupo elege um líder
que gera e distribui ao grupo a chave usada para gerar os MACs durante uma sessão^2. O critério de
formação de grupo deve ser especificado por cada projeto. Agentes podem se juntar ao grupo sempre que
cumprirem o critério. Podem também deixar o grupo a qualquer momento, por exemplo, em função de
falhas. O ingresso deve ser explicitado através de uma **mensagem de interesse de ingresso** (i.e. com
um type específico para este propósito). A saída de agentes dos grupos não precisa ser explicitada através
de mensagens. O líder eleito de cada grupo passa também a ser a base para a sincronização temporal
definida na seção 4.

**Mensagens**

Nesta etapa, as mensagens seguem o seguinte formato:
I = {origin, timestamp, type, period, MAC}
R = {origin, timestamp, type, value, MAC}
PTP = {origin, timestamp, type}
J = {origin, timestamp, type}

## 7. Mobilidade e Simulação Realista

Agentes móveis podem deixar um grupo e passar a integrar outro em função da própria mobilidade.
Quando ingressam em um novo grupo, precisam inicialmente autenticar-se para receber a chave de
sessão definida na seção 5. Todavia, isto não é suficiente para que a comunicação flua, pois os agentes do
novo grupo não receberam suas mensagens de interesse. A repetição de tais interesses ao novo grupo
deve ser automatizada nesta etapa. Nesta etapa, uma simulação automotiva realista será disponibilizada
para que os grupos integrem seus projetos e tenham assim uma validação realista.

## Revisão das Avaliações

Juntamente com a etapa 7 do projeto, a consolidação das correções propostas nas etapas
anteriores pode ser feita com o potencial de ajustar em até dois pontos a nota de cada etapa anteriormente
avaliada.

(^2) Interessados em segurança cibernética podem fazer esta etapa com SSL, fora do protocolo, e
podem também ajustar a duração das sessões para aumentar a segurança.
