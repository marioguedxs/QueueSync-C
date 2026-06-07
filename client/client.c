/*
 * ============================================================================
 *  QueueSync C - Cliente (Terminal de Atendimento)
 * ============================================================================
 *  Descrição: Cliente TCP que se conecta ao servidor QueueSync para solicitar
 *             senhas de atendimento. Possui interface simples via linha de
 *             comando (CLI) onde o operador pressiona ENTER para gerar uma
 *             nova senha ou 'Q' para sair.
 *
 *  Compilação: gcc client.c -o client.exe -lws2_32
 *  Execução:   client.exe <IP_DO_SERVIDOR>
 *               Exemplos:
 *                 client.exe 127.0.0.1        (mesmo notebook)
 *                 client.exe 192.168.1.105    (outro notebook via Wi-Fi)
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

#define PORTA       8080    /* Porta TCP do servidor QueueSync         */
#define BUFFER_TAM  256     /* Tamanho do buffer de comunicação        */

/* ======================== FUNÇÃO PRINCIPAL ======================== */

int main(int argc, char *argv[]) {
    WSADATA    wsa_dados;
    SOCKET     cliente_socket;
    struct sockaddr_in servidor_endereco;
    char       buffer[BUFFER_TAM];
    char       input[BUFFER_TAM];
    int        bytes_recebidos;

    /* -------- Banner de inicialização -------- */
    printf("============================================\n");
    printf("    QueueSync C - Terminal de Atendimento    \n");
    printf("============================================\n\n");

    /* -------- Validação dos argumentos -------- */
    /*
     * O IP do servidor deve ser passado como argumento na linha de comando.
     * Isso permite que o mesmo executável funcione tanto no notebook local
     * (127.0.0.1) quanto no notebook remoto (IP do Wi-Fi).
     */
    if (argc < 2) {
        printf("[ERRO] IP do servidor nao informado.\n");
        printf("Uso: %s <IP_DO_SERVIDOR>\n", argv[0]);
        printf("  Exemplos:\n");
        printf("    %s 127.0.0.1       (mesmo computador)\n", argv[0]);
        printf("    %s 192.168.1.105   (outro computador na rede)\n", argv[0]);
        return 1;
    }

    /* -------- 1. Inicializar Winsock -------- */
    /*
     * WSAStartup inicializa a biblioteca Winsock.
     * Necessário antes de usar qualquer função de rede no Windows.
     */
    if (WSAStartup(MAKEWORD(2, 2), &wsa_dados) != 0) {
        printf("[ERRO] Falha ao inicializar Winsock. Codigo: %d\n", WSAGetLastError());
        return 1;
    }
    printf("[CLIENTE] Winsock inicializado.\n");

    /* -------- 2. Criar Socket TCP -------- */
    /*
     * Cria um socket TCP/IPv4 para comunicação com o servidor.
     * AF_INET     = endereçamento IPv4
     * SOCK_STREAM = protocolo TCP (orientado a conexão, confiável)
     */
    cliente_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (cliente_socket == INVALID_SOCKET) {
        printf("[ERRO] Falha ao criar socket. Codigo: %d\n", WSAGetLastError());
        WSACleanup();
        return 1;
    }
    printf("[CLIENTE] Socket criado.\n");

    /* -------- 3. Configurar endereço do servidor -------- */
    /*
     * inet_addr() converte o IP em formato string (ex: "192.168.1.105")
     * para o formato binário usado pela struct sockaddr_in.
     * htons() converte a porta para network byte order (big-endian).
     */
    servidor_endereco.sin_family      = AF_INET;
    servidor_endereco.sin_addr.s_addr = inet_addr(argv[1]);
    servidor_endereco.sin_port        = htons(PORTA);

    /* Verifica se o IP fornecido é válido */
    if (servidor_endereco.sin_addr.s_addr == INADDR_NONE) {
        printf("[ERRO] Endereco IP invalido: %s\n", argv[1]);
        closesocket(cliente_socket);
        WSACleanup();
        return 1;
    }

    /* -------- 4. Conectar ao Servidor -------- */
    /*
     * connect() estabelece a conexão TCP com o servidor.
     * Se o servidor não estiver rodando ou o IP estiver errado,
     * a função retorna SOCKET_ERROR.
     */
    printf("[CLIENTE] Conectando ao servidor %s:%d...\n", argv[1], PORTA);

    if (connect(cliente_socket, (struct sockaddr *)&servidor_endereco,
                sizeof(servidor_endereco)) == SOCKET_ERROR) {
        printf("[ERRO] Falha ao conectar ao servidor. Codigo: %d\n", WSAGetLastError());
        printf("  Verifique se:\n");
        printf("    1. O servidor esta rodando\n");
        printf("    2. O IP '%s' esta correto\n", argv[1]);
        printf("    3. O firewall permite conexoes na porta %d\n", PORTA);
        closesocket(cliente_socket);
        WSACleanup();
        return 1;
    }

    printf("[CLIENTE] Conectado ao servidor QueueSync com sucesso!\n\n");

    /* -------- 5. Loop do Menu Principal -------- */
    /*
     * Loop interativo onde o operador pode:
     *   - Pressionar ENTER para solicitar uma nova senha
     *   - Digitar 'Q' ou 'q' para encerrar a conexão
     */
    while (1) {
        printf("--------------------------------------------\n");
        printf("  Pressione ENTER para gerar nova senha\n");
        printf("  Digite 'Q' para sair\n");
        printf("--------------------------------------------\n");
        printf("> ");

        /* Lê a entrada do usuário */
        if (fgets(input, sizeof(input), stdin) == NULL) {
            break;  /* Erro na leitura (EOF) */
        }

        /* Remove o '\n' do final */
        input[strcspn(input, "\r\n")] = '\0';

        /* --- Verificar se o usuário quer sair --- */
        if (input[0] == 'Q' || input[0] == 'q') {
            printf("\n[CLIENTE] Encerrando conexao...\n");
            break;
        }

        /* --- Solicitar nova senha --- */
        /*
         * Envia o comando "NOVA_SENHA" para o servidor.
         * O servidor irá processar, gerar a próxima senha sequencial,
         * e enviar de volta.
         */
        {
        const char *comando = "NOVA_SENHA";
        if (send(cliente_socket, comando, (int)strlen(comando), 0) == SOCKET_ERROR) {
            printf("[ERRO] Falha ao enviar comando. O servidor pode ter caido.\n");
            printf("       Codigo de erro: %d\n", WSAGetLastError());
            break;
        }

        /* --- Receber a senha do servidor --- */
        memset(buffer, 0, BUFFER_TAM);
        bytes_recebidos = recv(cliente_socket, buffer, BUFFER_TAM - 1, 0);

        if (bytes_recebidos <= 0) {
            /*
             * Se recv retorna 0: o servidor fechou a conexão.
             * Se recv retorna < 0: erro na comunicação.
             * Em ambos os casos, avisamos o operador e encerramos.
             */
            printf("\n[ERRO] Conexao com o servidor perdida!\n");
            printf("       O servidor pode ter sido encerrado.\n");
            break;
        }

        /* Garante que a string está terminada corretamente */
        buffer[bytes_recebidos] = '\0';

        /* Exibe a senha gerada com destaque visual */
        printf("\n");
        printf("  +------------------------------+\n");
        printf("  |    SENHA GERADA: %-10s  |\n", buffer);
        printf("  +------------------------------+\n");
        printf("\n");
        } /* fim do bloco comando */
    }

    /* -------- 6. Cleanup -------- */
    /*
     * Fecha o socket e limpa os recursos do Winsock.
     * Essa limpeza é importante para liberar recursos do sistema.
     */
    closesocket(cliente_socket);
    WSACleanup();

    printf("[CLIENTE] Desconectado. Ate mais!\n");

    return 0;
}
