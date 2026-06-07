/*
 * ============================================================================
 *  QueueSync C - Servidor Central
 * ============================================================================
 *  Descrição: Servidor TCP multi-threaded que gerencia a geração sequencial
 *             de senhas de atendimento. Utiliza Mutex para garantir que não
 *             haja senhas duplicadas mesmo com múltiplos clientes simultâneos.
 *
 *  Compilação: gcc server.c -o server.exe -lws2_32
 *  Execução:   server.exe
 *
 *  Disciplina: Programação de Software Básico em C (ARA0363)
 * ============================================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * WIN32_LEAN_AND_MEAN evita conflitos entre winsock2.h e windows.h,
 * pois impede que windows.h inclua winsock.h (versão antiga).
 */
#define WIN32_LEAN_AND_MEAN

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

/* ========================== CONSTANTES ========================== */

#define PORTA       8080    /* Porta TCP onde o servidor escuta         */
#define BACKLOG     5       /* Fila máxima de conexões pendentes        */
#define BUFFER_TAM  256     /* Tamanho do buffer de comunicação         */

/* ======================== VARIÁVEIS GLOBAIS ====================== */

int    senha_atual = 0;     /* Contador sequencial de senhas            */
HANDLE hMutex;              /* Mutex para proteger o acesso ao contador */

/* ====================== FUNÇÕES AUXILIARES ======================= */

/*
 * Função: obter_timestamp
 * -----------------------
 * Retorna a hora atual formatada como [HH:MM:SS] para exibição no log.
 *
 * buffer: ponteiro para o buffer onde o timestamp será escrito
 * tam:    tamanho do buffer
 */
void obter_timestamp(char *buffer, int tam) {
    SYSTEMTIME st;
    GetLocalTime(&st);
    snprintf(buffer, tam, "[%02d:%02d:%02d]", st.wHour, st.wMinute, st.wSecond);
}

/* =================== THREAD DE TRATAMENTO ======================== */

/*
 * Função: tratar_cliente
 * ----------------------
 * Thread dedicada a cada cliente conectado. Fica em loop aguardando
 * comandos do cliente. Quando recebe "NOVA_SENHA", gera uma senha
 * sequencial de forma thread-safe usando Mutex.
 *
 * Tratamento de desconexão:
 *   - Se recv() retorna 0: o cliente fechou a conexão normalmente
 *   - Se recv() retorna < 0: ocorreu um erro na comunicação
 *   Em ambos os casos, o socket é fechado e a thread encerra.
 *
 * parametro: ponteiro para o SOCKET do cliente (alocado dinamicamente)
 */
DWORD WINAPI tratar_cliente(LPVOID parametro) {
    /* Recupera o socket do cliente e libera a memória alocada */
    SOCKET cliente_socket = *((SOCKET *)parametro);
    free(parametro);

    char buffer[BUFFER_TAM];
    char timestamp[32];
    int  bytes_recebidos;

    /* Identifica o cliente pelo número do socket (para log) */
    obter_timestamp(timestamp, sizeof(timestamp));
    printf("%s [SERVIDOR] Nova thread criada para o cliente (socket %lld)\n",
           timestamp, (long long)cliente_socket);

    /* Loop principal de comunicação com este cliente */
    while (1) {
        /* Limpa o buffer e aguarda dados do cliente */
        memset(buffer, 0, BUFFER_TAM);
        bytes_recebidos = recv(cliente_socket, buffer, BUFFER_TAM - 1, 0);

        /* --- Tratamento de desconexão --- */
        if (bytes_recebidos <= 0) {
            obter_timestamp(timestamp, sizeof(timestamp));
            if (bytes_recebidos == 0) {
                printf("%s [SERVIDOR] Cliente (socket %lld) desconectou normalmente.\n",
                       timestamp, (long long)cliente_socket);
            } else {
                printf("%s [SERVIDOR] Erro na comunicacao com cliente (socket %lld). Codigo: %d\n",
                       timestamp, (long long)cliente_socket, WSAGetLastError());
            }
            /* Fecha o socket deste cliente e encerra a thread */
            closesocket(cliente_socket);
            return 0;
        }

        /* Remove possível '\n' do final da mensagem recebida */
        buffer[strcspn(buffer, "\r\n")] = '\0';

        /* --- Processamento do comando --- */
        if (strcmp(buffer, "NOVA_SENHA") == 0) {
            char senha[16];

            /*
             * seção critica - Protegida por Mutex
             * Garante que apenas uma thread por vez incrementa o contador,
             * evitando condição de corrida (race condition) e senhas duplicadas.
             */
            WaitForSingleObject(hMutex, INFINITE);   /* Trava o mutex */
            senha_atual++;
            snprintf(senha, sizeof(senha), "A%03d", senha_atual);
            ReleaseMutex(hMutex);                     /* Destrava o mutex */

            /* Envia a senha gerada de volta ao cliente */
            send(cliente_socket, senha, (int)strlen(senha), 0);

            /* Log no console do servidor */
            obter_timestamp(timestamp, sizeof(timestamp));
            printf("%s [SERVIDOR] Senha gerada: %s -> Cliente (socket %lld)\n",
                   timestamp, senha, (long long)cliente_socket);

        } else {
            /* Comando desconhecido - envia mensagem de erro */
            const char *msg_erro = "ERRO: Comando nao reconhecido.";
            send(cliente_socket, msg_erro, (int)strlen(msg_erro), 0);

            obter_timestamp(timestamp, sizeof(timestamp));
            printf("%s [SERVIDOR] Comando desconhecido recebido: \"%s\"\n",
                   timestamp, buffer);
        }
    }
}

/* ======================== FUNÇÃO PRINCIPAL ======================== */

int main(void) {
    WSADATA     wsa_dados;
    SOCKET      servidor_socket;
    SOCKET      cliente_socket;
    struct sockaddr_in servidor_endereco;
    struct sockaddr_in cliente_endereco;
    int         cliente_endereco_tam = sizeof(cliente_endereco);
    char        timestamp[32];

    /* -------- Banner de inicialização -------- */
    printf("============================================\n");
    printf("       QueueSync C - Servidor Central       \n");
    printf("============================================\n\n");

    /* -------- 1. Inicializar Winsock -------- */
    /*
     * WSAStartup inicializa a biblioteca Winsock.
     * MAKEWORD(2,2) solicita a versão 2.2 do Winsock.
     */
    if (WSAStartup(MAKEWORD(2, 2), &wsa_dados) != 0) {
        printf("[ERRO] Falha ao inicializar Winsock. Codigo: %d\n", WSAGetLastError());
        return 1;
    }
    obter_timestamp(timestamp, sizeof(timestamp));
    printf("%s [SERVIDOR] Winsock inicializado com sucesso.\n", timestamp);

    /* -------- 2. Criar Mutex -------- */
    /*
     * O Mutex (Mutual Exclusion) é um mecanismo de sincronização que garante
     * que apenas uma thread por vez acesse a seção crítica do código
     * (incremento do contador de senhas).
     */
    hMutex = CreateMutex(NULL, FALSE, NULL);
    if (hMutex == NULL) {
        printf("[ERRO] Falha ao criar Mutex. Codigo: %lu\n", GetLastError());
        WSACleanup();
        return 1;
    }
    obter_timestamp(timestamp, sizeof(timestamp));
    printf("%s [SERVIDOR] Mutex criado com sucesso.\n", timestamp);

    /* -------- 3. Criar Socket TCP -------- */
    /*
     * socket(AF_INET, SOCK_STREAM, 0) cria um socket TCP/IPv4.
     * AF_INET     = endereçamento IPv4
     * SOCK_STREAM = protocolo TCP (orientado a conexão)
     */
    servidor_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (servidor_socket == INVALID_SOCKET) {
        printf("[ERRO] Falha ao criar socket. Codigo: %d\n", WSAGetLastError());
        CloseHandle(hMutex);
        WSACleanup();
        return 1;
    }
    obter_timestamp(timestamp, sizeof(timestamp));
    printf("%s [SERVIDOR] Socket TCP criado.\n", timestamp);

    /* -------- 4. Configurar e fazer Bind -------- */
    /*
     * bind() associa o socket a um endereço IP e porta.
     * INADDR_ANY permite que o servidor aceite conexões em qualquer
     * interface de rede (localhost, Wi-Fi, Ethernet, etc).
     */
    servidor_endereco.sin_family      = AF_INET;
    servidor_endereco.sin_addr.s_addr = INADDR_ANY;
    servidor_endereco.sin_port        = htons(PORTA);

    if (bind(servidor_socket, (struct sockaddr *)&servidor_endereco,
             sizeof(servidor_endereco)) == SOCKET_ERROR) {
        printf("[ERRO] Falha no bind. A porta %d pode estar em uso. Codigo: %d\n",
               PORTA, WSAGetLastError());
        closesocket(servidor_socket);
        CloseHandle(hMutex);
        WSACleanup();
        return 1;
    }
    obter_timestamp(timestamp, sizeof(timestamp));
    printf("%s [SERVIDOR] Bind realizado na porta %d.\n", timestamp, PORTA);

    /* -------- 5. Escutar Conexões -------- */
    /*
     * listen() coloca o socket em modo de escuta.
     * BACKLOG define quantas conexões podem ficar na fila de espera
     * antes de serem rejeitadas.
     */
    if (listen(servidor_socket, BACKLOG) == SOCKET_ERROR) {
        printf("[ERRO] Falha no listen. Codigo: %d\n", WSAGetLastError());
        closesocket(servidor_socket);
        CloseHandle(hMutex);
        WSACleanup();
        return 1;
    }

    obter_timestamp(timestamp, sizeof(timestamp));
    printf("%s [SERVIDOR] Aguardando conexoes na porta %d...\n\n", timestamp, PORTA);

    /* -------- 6. Loop Principal - Aceitar Conexões -------- */
    /*
     * Loop infinito onde o servidor fica aguardando novas conexões.
     * Para cada cliente que conecta, uma nova thread é criada para
     * tratar a comunicação de forma independente (concorrente).
     */
    while (1) {
        /* accept() bloqueia até um novo cliente se conectar */
        cliente_socket = accept(servidor_socket,
                                (struct sockaddr *)&cliente_endereco,
                                &cliente_endereco_tam);

        if (cliente_socket == INVALID_SOCKET) {
            obter_timestamp(timestamp, sizeof(timestamp));
            printf("%s [SERVIDOR] Falha ao aceitar conexao. Codigo: %d\n",
                   timestamp, WSAGetLastError());
            continue;   /* Continua aguardando novas conexões */
        }

        /* Exibe informações do cliente que conectou */
        {
            char ip_str[INET_ADDRSTRLEN];
            inet_ntop(AF_INET, &cliente_endereco.sin_addr, ip_str, sizeof(ip_str));
            obter_timestamp(timestamp, sizeof(timestamp));
            printf("%s [SERVIDOR] Cliente conectado! IP: %s | Porta: %d\n",
                   timestamp,
                   ip_str,
                   ntohs(cliente_endereco.sin_port));
        }

        /*
         * Aloca memória para passar o socket do cliente para a thread.
         * Cada thread recebe sua própria cópia do socket para evitar
         * problemas de concorrência.
         */
        {
        SOCKET *cliente_socket_ptr = malloc(sizeof(SOCKET));
        if (cliente_socket_ptr == NULL) {
            printf("[ERRO] Falha ao alocar memoria para socket do cliente.\n");
            closesocket(cliente_socket);
            continue;
        }
        *cliente_socket_ptr = cliente_socket;

        /* Cria uma thread dedicada para tratar este cliente */
        {
        HANDLE hThread = CreateThread(
            NULL,                   /* Atributos de segurança padrão    */
            0,                      /* Tamanho da stack padrão          */
            tratar_cliente,         /* Função que a thread vai executar */
            cliente_socket_ptr,     /* Parâmetro passado para a função  */
            0,                      /* Flags (0 = executa imediatamente)*/
            NULL                    /* ID da thread (não precisamos)    */
        );

        if (hThread == NULL) {
            printf("[ERRO] Falha ao criar thread. Codigo: %lu\n", GetLastError());
            closesocket(cliente_socket);
            free(cliente_socket_ptr);
            continue;
        }

        /*
         * CloseHandle() libera o handle da thread, mas NÃO encerra a thread.
         * A thread continua executando de forma independente (detached).
         * Isso evita vazamento de handles do Windows.
         */
        CloseHandle(hThread);
        } /* fim do bloco hThread */
        } /* fim do bloco cliente_socket_ptr */
    }

    /* -------- 7. Cleanup (nunca alcançado neste loop infinito) -------- */
    closesocket(servidor_socket);
    CloseHandle(hMutex);
    WSACleanup();

    return 0;
}
