#include "socket_engine.hpp"

// Including each specific part of library to minimize static code size
#include <iostream>            // For printing error messages
#include <sys/socket.h>
#include <unistd.h>
#include <netinet/if_ether.h>
#include <linux/if_packet.h>
#include <net/if.h> 
#include <arpa/inet.h>
#include <string.h>

// Max packet size for ethernet is 1518 bytes
#define MAX_PACKET_SIZE 1518 // [TEMP] Not currently used

// Constructor of the Engine, just instantiates the socket correctly
SocketEngine::SocketEngine() {

    // 1. Start the Ethernet socket, raw and without IP
    _socket_fd = socket(AF_PACKET,SOCK_RAW,htons(ETH_P_ALL));
    if(_socket_fd < 0)
        {
        perror("Error in socket inicialization\n");
    }

    // 2. Get the index of the network interface "eth0" (Net. Interfaces are always defined by indexes)
    _interface_index = if_nametoindex("eth0");
    if (_interface_index == 0) {
        perror("Failed to get interface index for 'eth0'");
    }

    // 3. Prepare the address structure for binding (Default structure)
    struct sockaddr_ll socket_address;
    memset(&socket_address, 0, sizeof(socket_address)); // Zero out the structure

    // Fill in the required fields, using same configs as when creating socket
    socket_address.sll_family   = AF_PACKET;
    socket_address.sll_protocol = htons(ETH_P_ALL);
    socket_address.sll_ifindex  = _interface_index;

    // 4. Call bind() to lock the socket to the "eth0" interface
    if (bind(_socket_fd, (struct sockaddr*)&socket_address, sizeof(socket_address)) < 0) {
        perror("Failed to bind socket to interface 'eth0'");
    }
}

// Destructor of the Engine, just closes the socket and reports
SocketEngine::~SocketEngine() {
    if (_socket_fd >= 0) {
        close(_socket_fd);
        fprintf(stdout, "Socket closed successfully.");
    }
    else {
        fprintf(stderr, "Failed closing socket, beware of memory leaks.");
    }
}

// Method responsible for sending an ethernet package to eth0 through a rawsocket
int SocketEngine::send(const void* data, unsigned int size) {
    // Prepare the destination address structure
    struct sockaddr_ll dest_address;
    memset(&dest_address, 0, sizeof(dest_address)); // Zero out the structure
    dest_address.sll_ifindex = _interface_index;    // Specify network through index
    dest_address.sll_halen = ETH_ALEN;              // Specify lenght of MAC address

    // We get the destination MAC address directly from the first 6 bytes of the packet
    memcpy(&dest_address.sll_addr, data, ETH_ALEN);

    // Finally, with the structure ready, we send the packet with syscall
    int bytes_sent = sendto(_socket_fd, data, size, 0, 
                            (struct sockaddr*)&dest_address, sizeof(dest_address));

    if (bytes_sent < 0) {
        perror("Error sending packet");
    }

    return bytes_sent;
}

// This is the method responsible for receiving an ethernet packet through a raw socket
int SocketEngine::receive(void* data, unsigned int size) {
    // Clear the buffer before receiving new packet data
    memset(data, 0, size); // [TEMP] Not needed, but copied from rawsocket tutorial

    // Prepare a variable to get the package sender's address
    struct sockaddr saddr;
    int saddr_len = sizeof (saddr);
    
    //Receive a network packet and copy it to buffer informed in method call (blocking operation)
    int bytes_read;
    bytes_read = recvfrom(_socket_fd, data, size, 0, &saddr, (socklen_t *)&saddr_len);

    // Buflen represents the numbers of bytes read, so we check if the operation was successfull
    if(bytes_read<0) {
        perror("Error in receiving data");
        return -1;
    }
    return bytes_read;
}