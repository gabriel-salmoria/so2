#pragma once

#include <sys/timerfd.h>
#include <unistd.h>
#include <chrono>
#include <stdexcept>
#include <iostream>

// Encapsula um timerfd do Linux para criar eventos periódicos
// ou one-shot baseados no CLOCK_REALTIME, essencial para
// protocolos de sincronização de tempo como PTP/SPTP.

class PeriodicTimer {
public:

    PeriodicTimer() {
        _fd = timerfd_create(CLOCK_REALTIME, 0);
        if (_fd == -1) {
            throw std::runtime_error("Falha ao criar timerfd");
        }
    }

    ~PeriodicTimer() {
        if (_fd != -1) {
            close(_fd);
        }
    }

    // Impede cópias
    PeriodicTimer(const PeriodicTimer&) = delete;
    PeriodicTimer& operator=(const PeriodicTimer&) = delete;

    // Inicia um timer periódico que expira em intervalos fixos.
    void start_periodic(std::chrono::microseconds period) {
        struct itimerspec new_value;
        
        // Converte o período para timespec
        auto secs = std::chrono::duration_cast<std::chrono::seconds>(period);
        auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(period % std::chrono::seconds(1));
        
        new_value.it_interval.tv_sec = secs.count();
        new_value.it_interval.tv_nsec = ns.count();

        // Pega o tempo atual para alinhar o timer
        struct timespec now_spec;
        clock_gettime(CLOCK_REALTIME, &now_spec);
        
        // Define a primeira expiração para ser "agora" + 1 período.
        // O TFD_TIMER_ABSTIME garante que o timer é absoluto e não relativo.
        new_value.it_value.tv_sec = now_spec.tv_sec + secs.count();
        new_value.it_value.tv_nsec = now_spec.tv_nsec + ns.count();
        
        // Normaliza o timespec (caso nanossegundos > 1 bilhão)
        new_value.it_value.tv_sec += new_value.it_value.tv_nsec / 1000000000;
        new_value.it_value.tv_nsec %= 1000000000;

        // Inicia o timer em modo absoluto (TFD_TIMER_ABSTIME)
        if (timerfd_settime(_fd, TFD_TIMER_ABSTIME, &new_value, NULL) == -1) {
            throw std::runtime_error("Falha ao armar o timerfd (periódico)");
        }
    }

    /**
     * @brief Inicia um timer "one-shot" que dispara apenas uma vez.
     * @param delay O tempo de espera a partir de "agora".
     */
    void start_oneshot(std::chrono::microseconds delay) {
        struct itimerspec new_value;

        // O intervalo é zero para um timer one-shot
        new_value.it_interval.tv_sec = 0;
        new_value.it_interval.tv_nsec = 0;

        // Pega o tempo atual
        struct timespec now_spec;
        clock_gettime(CLOCK_REALTIME, &now_spec);

        // Converte o delay para timespec
        auto secs_delay = std::chrono::duration_cast<std::chrono::seconds>(delay);
        auto ns_delay = std::chrono::duration_cast<std::chrono::nanoseconds>(delay % std::chrono::seconds(1));

        // Define a expiração para "agora" + delay
        new_value.it_value.tv_sec = now_spec.tv_sec + secs_delay.count();
        new_value.it_value.tv_nsec = now_spec.tv_nsec + ns_delay.count();

        // Normaliza o timespec
        new_value.it_value.tv_sec += new_value.it_value.tv_nsec / 1000000000;
        new_value.it_value.tv_nsec %= 1000000000;

        // Inicia o timer em modo absoluto
        if (timerfd_settime(_fd, TFD_TIMER_ABSTIME, &new_value, NULL) == -1) {
            throw std::runtime_error("Falha ao armar o timerfd (one-shot)");
        }
    }

    // Bloqueia a thread até que o timer expire.
    uint64_t wait() {
        uint64_t expirations;
        // O read() é bloqueante e só retorna quando o timer disparar.
        ssize_t s = read(_fd, &expirations, sizeof(uint64_t));
        
        if (s != sizeof(uint64_t)) {
            // Se _running for false, podemos ter sido interrompidos
            return 0;
        }
        return expirations;
    }

 
    void stop() {
        struct itimerspec new_value;
        new_value.it_interval.tv_sec = 0;
        new_value.it_interval.tv_nsec = 0;
        new_value.it_value.tv_sec = 0;
        new_value.it_value.tv_nsec = 0;
        
        timerfd_settime(_fd, 0, &new_value, NULL);
    }

    // Força o desbloqueio do 'wait()' fechando o file descriptor.
     // Útil para acordar a thread na hora de finalizar.
    void interrupt() {
        if (_fd != -1) {
            close(_fd);
            _fd = -1;
        }
    }

private:
    int _fd;
};