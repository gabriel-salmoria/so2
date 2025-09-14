#ifndef CONCURRENT_OBSERVER_H
#define CONCURRENT_OBSERVER_H

#include <set>
#include <queue>
#include <mutex>
#include <condition_variable>

#include <iostream>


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
            std::cout << "[Observer::update] Pushing data, count before: " << _count << std::endl;
            _data.push(d);
            ++_count;
            std::cout << "[Observer::update] Data pushed, count after: " << _count << std::endl;
        }
        _cv.notify_one();
        std::cout << "[Observer::update] Notified one." << std::endl;
    }

    Data updated() {
        std::unique_lock<std::mutex> lock(_mtx);
        std::cout << "[Observer::updated] Waiting, count: " << _count << std::endl;

        _cv.wait(lock, [&]{
            std::cout << "[updated] checking predicate, count=" << _count << std::endl;
            return _count > 0;
        });

        std::cout << "[Observer::updated] Woke up, count: " << _count << std::endl;
        Data val = _data.front();
        _data.pop();
        --_count;
        std::cout << "[Observer::updated] Returning data, count after: " << _count << std::endl;
        return val;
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
