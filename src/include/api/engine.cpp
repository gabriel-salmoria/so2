#include "engine.hpp"

// C/C++ System headers needed for socket programming.
// You will need to include headers for socket(), recvfrom(), sendto(), close(), etc.
// Examples: <sys/socket.h>, <unistd.h>, <netinet/if_ether.h>, <linux/if_packet.h>, <arpa/inet.h>
#include <iostream>            // For printing error messages
#include <sys/socket.h>
#include <unistd.h>
#include <netinet/if_ether.h>
#include <linux/if_packet.h>
#include <arpa/inet.h>
#include <string.h>

// Max packet size for ethernet is 1518 bytes
#define MAX_PACKET_SIZE 1518 // [TEMP] Not currently used

// Constructor of the RawSocketEngine, just instantiates the socket correctly
Engine::Engine() {
    _socket_fd = socket(AF_PACKET,SOCK_RAW,htons(ETH_P_ALL));
    if(_socket_fd < 0)
        {
        fprintf(stderr, "error in initializing socket\n");
    }
    // [TEMP] A bind to the correct network may be needed, but I think there is only the correct one
}

// ## Destructor Implementation ##
Engine::~Engine() {
    // 1. Log that you are closing the socket.
    // 2. Check if your socket file descriptor is valid (e.g., not -1).
    // 3. Call close() on your socket file descriptor to release the resource.
}

// ## Send Method Implementation ##
int Engine::send(const void* data, unsigned int size) {
    // This is where you'll use a system call to send data. `sendto()` is a good choice.
    // You will need to provide it with:
    // - The socket file descriptor (_socket_fd).
    // - The data buffer.
    // - The size of the data.
    // - Flags (usually 0).
    // - A destination address structure (you will need to construct this, specifying the interface).
    // Return the result of the `sendto()` call.
}

// This is the method responsible for receiving an ethernet packet through a raw socket
int Engine::receive(void* data, unsigned int size) {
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
        fprintf(stderr, "error in receiving data\n");
        return -1;
    }
    return bytes_read;
}