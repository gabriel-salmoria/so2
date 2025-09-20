#ifndef CONCURRENT_OBSERVER_H
#define CONCURRENT_OBSERVER_H

#include <set>
#include <queue>
#include <mutex>
#include <condition_variable>


// Forward declarations (kept for your architecture)
template <typename T, typename Condition = void>
class Conditional_Data_Observer;

template <typename T, typename Condition = void>
class Conditionally_Data_Observed;



// forward declaration so that we can friend the class
template<typename D, typename C = void>
class Concurrent_Observer;



// definition for the Observed class
template<typename Data, typename Condition = void>
class Concurrent_Observed {
    friend class Concurrent_Observer<Data, Condition>;

public:
    typedef Data Observed_Data;
    typedef Condition Observing_Condition;

    struct Compare {
        bool operator()(
            const Concurrent_Observer<Data,Condition>* a,
            const Concurrent_Observer<Data,Condition>* b
        ) const {
            return a->rank() < b->rank();
        }
    };

    typedef std::set<Concurrent_Observer<Data, Condition>*, Compare> Observers;

public:
    Concurrent_Observed() {}
    ~Concurrent_Observed() {}

    void attach(Concurrent_Observer<Data, Condition> * o, Condition c) {
        o->_rank = c;
        _observers.insert(o);
    }

    // possibly will remove the condition from this function
    void detach(Concurrent_Observer<Data, Condition> * o, Condition c) {
        _observers.erase(o);
    }

    bool notify(Condition c, Data d) {
        bool notified = false;

        for (auto obs : _observers) {
            if (obs->rank() == c) {
                obs->update(c, d);
                notified = true;
            }
        }

        return notified;
    }

private:
    Observers _observers;
};


// actual definition for the observer class
template<typename Data, typename Condition>
class Concurrent_Observer {
    friend class Concurrent_Observed<Data, Condition>;

public:
    typedef Data Observed_Data;
    typedef Condition Observing_Condition;

public:
    Concurrent_Observer() : _count(0) {}
    ~Concurrent_Observer() {}


    virtual void update(Condition, Data  d) {
        {
            std::lock_guard<std::mutex> lock(_mtx);
            _data.push(d);
            ++_count;
        }
        _cv.notify_one();
    }

    Data updated() {
        std::unique_lock<std::mutex> lock(_mtx);

        _cv.wait(lock, [&]{
            return _count > 0;
        });

        Data val = _data.front();
        _data.pop();
        --_count;
        return val;
    }

    /**
     * @brief Espera por um item por um período de tempo limitado.
     * * @param timeout O tempo máximo de espera.
     * @return O item de dados se um chegar a tempo, ou nullptr se o timeout ocorrer.
     */
    Data updated_for(const std::chrono::milliseconds& timeout) {
        std::unique_lock<std::mutex> lock(_mtx);

        // Espera no máximo pelo tempo de timeout.
        if (_cv.wait_for(lock, timeout, [&]{ return _count > 0; })) {
            // Se wait_for retornou true, significa que a condição foi satisfeita.
            Data val = _data.front();
            _data.pop();
            --_count;
            return val;
        }

        // Se wait_for retornou false, o timeout foi atingido.
        return Data{};
    }

    Condition rank() const { return _rank; }

private:
    // stl equivalent of the definitions of the API, so that
    // we don't implement every single thing
    std::queue<Data> _data;
    std::mutex _mtx;

    std::condition_variable _cv;

    int _count;
    Condition _rank;
};

#endif // CONCURRENT_OBSERVER_H
