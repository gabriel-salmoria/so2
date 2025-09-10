#pragma once

#include <atomic>
#include <cstdint>
#include <pthread.h> // Para o mutex partilhado entre processos
#include <semaphore.h> // Para os semáforos partilhados entre processos

#include "traits.hpp" // Para aceder ao MTU

// --- Constantes Configuráveis ---

// O número máximo de componentes/processos que podem existir no sistema.
// Isto define o número de "caixas de correio".
constexpr int MAX_COMPONENTS = 32;

// O número total de buffers de dados no "armazém" partilhado.
// Este é o número máximo de mensagens "em trânsito" no sistema.
constexpr int SHM_BUFFER_POOL_SIZE = 256;

// A capacidade de cada caixa de correio individual (quantas notificações pode conter).
constexpr int MAILBOX_CAPACITY = 64;


// --- Estruturas da Memória Partilhada ---

/**
 * @brief Representa um único buffer de dados no "armazém".
 * Contém o payload real da mensagem e a sua informação de controlo.
 */
struct DataBuffer {
    // Contador de referências atómico. É decrementado por cada consumidor.
    // O último a decrementar (para zero) liberta este buffer.
    std::atomic<int32_t> ref_count;

    // O ID do componente que originou a mensagem (para respostas).
    uint32_t origin_component_id;

    // O payload da mensagem. A mensagem é escrita aqui APENAS UMA VEZ.
    unsigned char payload[Traits<RT_CSVP>::MTU];
};

/**
 * @brief Representa a "caixa de correio" individual de cada componente.
 * É uma fila circular que armazena APENAS índices para os DataBuffers.
 */
struct ConsumerMailbox {
    // Semáforo para notificar o consumidor de que há novas mensagens para ele.
    // O consumidor fica bloqueado em `sem_wait()` neste semáforo.
    sem_t items_available;

    // Semáforo para controlo de fluxo (back-pressure).
    // O Gateway fica bloqueado aqui se a caixa de correio estiver cheia.
    sem_t slots_available;

    // `head`: Onde o Gateway escreve o próximo índice. Modificado apenas pelo Gateway.
    // `tail`: De onde o Consumidor lê o próximo índice. Modificado apenas pelo Consumidor.
    // `volatile` impede otimizações do compilador que poderiam quebrar a lógica concorrente.
    volatile uint32_t head;
    volatile uint32_t tail;

    // A fila em si, que contém os índices para o buffer_pool.
    uint32_t buffer_indices[MAILBOX_CAPACITY];
};

/**
 * @brief A estrutura completa que representa todo o segmento de memória partilhada.
 */
struct SharedMemoryLayout {

    // Barreira para os componentes esperarem o gateway inicaiar a memoria compartilhada
    sem_t init_barrier;
    // --- O "Armazém" de Dados ---
    // O pool de buffers onde os dados das mensagens realmente vivem.
    DataBuffer buffer_pool[SHM_BUFFER_POOL_SIZE];

    // --- A Gestão de Buffers Livres ---
    // Um mutex para proteger o acesso à lista de buffers livres.
    // Precisa de ser inicializado como partilhado entre processos.
    pthread_mutex_t free_list_mutex;

    // Uma fila circular simples para os índices dos buffers livres.
    volatile uint32_t free_list_head;
    volatile uint32_t free_list_tail;
    uint32_t free_list_indices[SHM_BUFFER_POOL_SIZE];

    // --- As "Caixas de Correio" ---
    // Um array de mailboxes, uma para cada componente potencial no sistema.
    ConsumerMailbox mailboxes[MAX_COMPONENTS];
};