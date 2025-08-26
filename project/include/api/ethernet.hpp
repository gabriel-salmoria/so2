#ifndef ETHERNET_HPP
#define ETHERNET_HPP

#include <cstdint>

class Ethernet {
public:
    using Protocol = uint16_t;

    enum EtherType : Protocol {
        TEST_PROTOCOL = 0x88B5,
        RT_CSVP = 0x88B6 // CRITICAL SYSTEM VEHICULAR PROTOCOL
    };

    // Max packet size for ethernet is 1518 bytes
    static const unsigned int MAX_ETHER_PACKET_SIZE = 1518;

    struct Address {
        uint8_t bytes[6];
    };

    struct Frame {
        Address mac_destination;
        Address mac_source;
        Protocol protocol;
        uint8_t payload[1500]; //[TEMP] Futuramente, trocar isso para fazer de forma dinamica, utilizando buffer (forma padrão para redes)
    } __attribute__((packed)); //

    struct Header {
        Address mac_destination;
        Address mac_source;
        Protocol protocol;
    } __attribute__((packed)); //

    // Apenas a DECLARAÇÃO da constante estática
    static const Address BROADCAST;
};

// Perguntar sobre aquilo de inverter bytes
#endif
