#include "helpers/ethernet.hpp" // Inclua o header correspondente

// A DEFINIÇÃO e INICIALIZAÇÃO da constante estática
const Ethernet::Address Ethernet::BROADCAST = {{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}};

// Inicialização dos MACs dos Líderes
const Ethernet::Address Ethernet::LEADER_GROUP_0 = {{0x52, 0x54, 0x00, 0x12, 0x34, 0x00}};
const Ethernet::Address Ethernet::LEADER_GROUP_1 = {{0x52, 0x54, 0x00, 0x12, 0x34, 0x03}};
const Ethernet::Address Ethernet::LEADER_GROUP_2 = {{0x52, 0x54, 0x00, 0x12, 0x34, 0x06}};
const Ethernet::Address Ethernet::LEADER_GROUP_3 = {{0x52, 0x54, 0x00, 0x12, 0x34, 0x09}};