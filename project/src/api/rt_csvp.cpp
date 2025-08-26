// In RT_CSVP.cpp
void RT_CSVP::update(MyNIC::Observed* obs, MyNIC::Protocol_Number prot, Buffer* buf) {
    // 1. Get the payload from the Ethernet frame.
    Ethernet::Frame* frame = reinterpret_cast<Ethernet::Frame*>(buf->data());

    // 2. Cast the payload to your protocol's header to read the port.
    RT_CSVP_Header* header = reinterpret_cast<RT_CSVP_Header*>(frame->payload);
    Port dest_port = header->dest_port; // Remember to handle network byte order (ntohs)

    // 3. Notify any Communicator listening on this port.
    // _observed is the static member inherited from the Protocol template.
    // It holds the list of subscribed Communicators.
    bool was_delivered = _observed.notify(dest_port, buf);

    // 4. If no Communicator was listening, we must free the buffer.
    if (!was_delivered) {
        _nic->free(buf);
    }
}