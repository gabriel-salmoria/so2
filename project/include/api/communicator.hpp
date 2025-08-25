#include "observer_interfaces.hpp"

template <typename Channel>
class Communicator //: public Concurrent_Observer<typename Channel::Observer::Observed_Data,
                   // typename Channel::Observer::Observing_Condition>
{

    class Message;

    typedef Concurrent_Observer<typename Channel::Observer::Observed_Data,
    typename Channel::Observer::Observing_Condition> Observer;
    typedef typename Channel::Buffer Buffer;
    typedef typename Channel::Address Address;

    public:
    Communicator(Channel * channel, Address address): _channel(channel), _address(address) {
        _channel->attach(this, address);
    }

    ~Communicator() {
        Channel::detach(this, _address);
    }

    // estes serão importantes agora.
    bool send(const Message * message);
    bool receive(Message * message);

    private:

    void update(
        typename Channel::Observed * obs,
        typename Channel::Observer::Observing_Condition c,
        Buffer * buf
    ) {
            Observer::update(c, buf); // releases the thread waiting for data
    }

    private:

    Channel * _channel;
    Address _address;
};
