#include <sys/ioctl.h>
#include <stdio.h>
#include <stdlib.h>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
// Network
class Ethernet; // all necessary definitions and formats
template <typename Engine>
class NIC: public Ethernet, public Conditional_Data_Observed<Buffer<Ethernet::Frame>,
Ethernet::Protocol>, private Engine
{
    public:
    static const unsigned int BUFFER_SIZE =
    Traits<NIC>::SEND_BUFFERS * sizeof(Buffer<Ethernet::Frame>) +
    Traits<NIC>::RECEIVE_BUFFERS * sizeof(Buffer<Ethernet::Frame>);
    typedef Ethernet::Address Address;
    typedef Ethernet::Protocol Protocol_Number;
    typedef Buffer<Ethernet::Frame> Buffer;
    typedef Conditional_Data_Observer<Buffer<Ethernet::Frame>, Ethernet::Protocol> Observer;
    typedef Conditionally_Data_Observed<Buffer<Ethernet::Frame>, Ethernet::Protocol> Observed;
    protected:
    NIC();
    public:
    ~NIC();


    int send(Ethernet::Address dst, Ethernet::Protocol prot, const void* data, unsigned int size) {

        Ethernet::Frame frame_ethernet;

        // Lê o MAC de origem da VM
        FILE *f = fopen("/sys/class/net/eth0/address", "r");
        if (!f) {
            perror("Não foi possível capturar o MAC address da origem");
            return -1;
        }

        unsigned int mac_source_vm[6];
        if (fscanf(f, "%02x:%02x:%02x:%02x:%02x:%02x",
                   &mac_source_vm[0], &mac_source_vm[1], &mac_source_vm[2],
                   &mac_source_vm[3], &mac_source_vm[4], &mac_source_vm[5]) != 6) {
            perror("Erro ao ler MAC address");
            fclose(f);
            return -1;
        }
        fclose(f);



        for (int i = 0; i < 6; i++) {
            frame_ethernet.mac_source.bytes[i] = static_cast<uint8_t>(mac_source_vm[i]);
            frame_ethernet.mac_destination.bytes[i] = dst[i];  // usa o endereço de destino passado
        }

        frame_ethernet.protocol = prot;

        // Copia payload
        if (size > sizeof(frame_ethernet.payload)) {
            fprintf(stderr, "Payload muito grande\n");
            return -1;
        }
        memcpy(frame_ethernet.payload, data, size);

        // Chamada para enviar (depende da implementação de Engine)
        int bytes_sent = this->engine.send(&frame_ethernet,sizeof(Ethernet::Frame));

        return bytes_sent;
    };
    int receive(Address * src, Protocol_Number * prot, void * data, unsigned int size) {
        // devolver um ponteiro do vetor que armazena os dados que vieram no pacote recebido

        Ethernet::Frame frame_ethernet;

        int bytes_received = this->engine.receive(&frame_ethernet, sizeof(Ethernet::Frame)); // tamanho do header (destino +origem_protocol) + tamanho do payload
        if (bytes_received <= 0) {
            perror("erro nos bytes recebidos");
            return -1;
        }

        // preenche a origem e o protocolo no frame
        if (src) {
            *src = frame_ethernet.mac_source;
        }
        if (prot) {
            *prot = frame_ethernet.protocol;
        }

        // copia o payload para o buffer
        unsigned int payload_size = bytes_received - (sizeof(Ethernet::Frame) - sizeof(frame_ethernet.payload));
        if (payload_size > size) {
        payload_size = size; // não copia mais que o buffer do usuário
        }
        memcpy(data, frame_ethernet.payload, payload_size);

        return payload_size; // RETORNA O NUMERO DE BYTES DO PAYLOAD COPIADO

    };
    Buffer * alloc(Address dst, Protocol_Number prot, unsigned int size);
    int send(Buffer * buf);
    void free(Buffer * buf);
    int receive(Buffer * buf, Address * src, Address * dst, void * data, unsigned int size);
    const Address & address();
    void address(Address address);
    const Statistics & statistics();
    void attach(Observer * obs, Protocol_Number prot); // possibly inherited
    void detach(Observer * obs, Protocol_Number prot); // possibly inherited
    private:
    Statistics _statistics;
    Buffer _buffer[BUFFER_SIZE];
};
