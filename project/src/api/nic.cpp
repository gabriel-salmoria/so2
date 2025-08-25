#include "api/nic.hpp"


#include <arpa/inet.h>  // Para htons e ntohs

#include <stdio.h>
#include <iostream>
#include <cstring>


NIC::NIC(Engine *engine) : _engine(engine) {
  // Lê o MAC da VM UMA VEZ e armazena
  FILE *f = fopen("/sys/class/net/eth0/address", "r");
  if (!f) {
    perror("NIC Error: Nao foi possivel capturar o MAC address da origem");
    return;
  }
  unsigned int mac_source_vm[6];

  if (fscanf(f, "%02x:%02x:%02x:%02x:%02x:%02x", &mac_source_vm[0],
             &mac_source_vm[1], &mac_source_vm[2], &mac_source_vm[3],
             &mac_source_vm[4], &mac_source_vm[5]) == 6) {
    for (int i = 0; i < 6; ++i) {
      _mac_address_source.bytes[i] = static_cast<uint8_t>(mac_source_vm[i]);
    }
  } else {
    perror("NIC Error: Erro ao ler MAC address");
  }
  fclose(f);
  std::cout << "NIC inicializada com MAC de origem." << std::endl;
}

NIC::~NIC() {}

int NIC::send(Address dest, Protocol prot, const void *data,
              unsigned int size) {

  Ethernet::Frame frame;

  frame.mac_destination = dest;
  frame.mac_source = _mac_address_source; // Usa o MAC armazenado
  frame.protocol = htons(prot);           // CONVERTE para a ordem da rede

  if (size > sizeof(frame.payload)) {
    std::cerr << "NIC Error: Payload muito grande" << std::endl;
    return -1;
  }
  memcpy(frame.payload, data, size);

  // O tamanho total a ser enviado é o do cabeçalho + payload
  unsigned int frame_size = (sizeof(Frame) - sizeof(frame.payload)) + size;
  return _engine->send(&frame, frame_size);
}

int NIC::receive(Address &src, Protocol &prot, void *data,
                 unsigned int max_size) {
  Ethernet::Frame frame;
  int bytes_received = _engine->receive(&frame, sizeof(Frame));

  if (bytes_received <= 0) {
    return -1;
  }

  src = frame.mac_source;
  prot = ntohs(frame.protocol); // CONVERTE de volta para a ordem do host

  // Calcula o tamanho real do payload recebido
  unsigned int header_size = sizeof(Frame) - sizeof(frame.payload);
  int payload_size = bytes_received - header_size;
  if (payload_size < 0)
    payload_size = 0;

  unsigned int copy_size = (payload_size > (int)max_size) ? max_size : payload_size;
  memcpy(data, frame.payload, copy_size);

  return copy_size;
}


Ethernet::Address const &NIC::address(){
    return _mac_address_source;
}
