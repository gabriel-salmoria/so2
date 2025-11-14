#pragma once


#include <cstdint>
#include <string>
#include <cstdio>
#include <cstring>

class Ethernet {
public:
    using Protocol = uint16_t;

    enum EtherType : Protocol {
        PTP = 0x88B5, // Clock Synchronization Protocol
        RT_CSVP = 0x88B6, // CRITICAL SYSTEM VEHICULAR PROTOCOL
        GMP = 0x88B7 // Group Membership Protocol
    };

    struct Address {
        uint8_t bytes[6];

        Address() = default;

        void init(const uint8_t* src) {
            std::memcpy(bytes, src, 6);
        }

        Address(const Address&) = default;
        Address& operator=(const Address&) = default;

        // Compara este Address com outro para verificar igualdade.
        bool operator==(const Address& other) const {
            return memcmp(bytes, other.bytes, 6) == 0;
        }



        // O operador de desigualdade é simplesmente a negação do de igualdade.
        bool operator!=(const Address& other) const {
            return !(*this == other);
        }

        // Necessária para o std::map do sptp
        bool operator<(const Address& other) const {
           return std::memcmp(bytes, other.bytes, 6) < 0;
    }

        // Converte o endereço MAC de 6 bytes para um formato de string imprimível.
        std::string to_string() const {
            char buf[18];
            snprintf(buf, sizeof(buf), "%02x:%02x:%02x:%02x:%02x:%02x",
                        bytes[0], bytes[1], bytes[2], bytes[3], bytes[4], bytes[5]);
            return std::string(buf);
        }
    };

    struct Frame {
        Address mac_destination;
        Address mac_source;
        Protocol protocol;
        long long timestamp;
        uint8_t payload[1492]; //[TEMP] Futuramente, trocar isso para fazer de forma dinamica, utilizando buffer (forma padrão para redes)
    } __attribute__((packed)); //

    struct Header {
        Address mac_destination;
        Address mac_source;
        Protocol protocol;
        long long timestamp;
    } __attribute__((packed)); //

    // Apenas a DECLARAÇÃO da constante estática
    static const Address BROADCAST;

    // MACs estáticos para os Líderes de Grupo
    static const Address LEADER_GROUP_0;
    static const Address LEADER_GROUP_1;
    static const Address LEADER_GROUP_2;
    static const Address LEADER_GROUP_3;
};