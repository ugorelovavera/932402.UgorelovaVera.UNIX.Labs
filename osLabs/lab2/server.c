#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdint.h>

/* Флаг «пришёл SIGHUP». volatile + sig_atomic_t — единственный
 * async-signal-safe способ обмена состоянием с обработчиком. */
static volatile sig_atomic_t was_sighup = 0;

static void sighup_handler(int signo)
{
    (void)signo;
    was_sighup = 1;   /* только запись флага, никакого printf */
}

int main(int argc, char **argv)
{
    int port = (argc > 1) ? atoi(argv[1]) : 8080;

    /* --- 1. Создание TCP-сокета --- */
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1) { perror("socket"); return EXIT_FAILURE; }

    /* --- 2. SO_REUSEADDR: чтобы после перезапуска не ловить EADDRINUSE --- */
    int opt = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR,
                   &opt, sizeof(opt)) == -1) {
        perror("setsockopt"); close(server_fd); return EXIT_FAILURE;
    }

    /* --- 3. Привязка к адресу и порту --- */
    struct sockaddr_in address;
    memset(&address, 0, sizeof(address));
    address.sin_family      = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port        = htons((uint16_t)port);

    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) == -1) {
        perror("bind"); close(server_fd); return EXIT_FAILURE;
    }

    /* --- 4. Режим прослушивания --- */
    if (listen(server_fd, 16) == -1) {
        perror("listen"); close(server_fd); return EXIT_FAILURE;
    }

    /* --- 5. Обработчик SIGHUP. sa_flags = 0 (без SA_RESTART),
     *        чтобы pselect() прерывался с EINTR при приходе сигнала. --- */
    struct sigaction action;
    memset(&action, 0, sizeof(action));
    action.sa_handler = sighup_handler;
    sigemptyset(&action.sa_mask);
    action.sa_flags = 0;

    if (sigaction(SIGHUP, &action, NULL) == -1) {
        perror("sigaction"); close(server_fd); return EXIT_FAILURE;
    }

    /* --- 6. Блокировка SIGHUP в основном потоке.
     *        Закрывает окно гонки между проверкой флага и входом в pselect. --- */
    sigset_t blocked_mask, original_mask;
    sigemptyset(&blocked_mask);
    sigaddset(&blocked_mask, SIGHUP);

    if (sigprocmask(SIG_BLOCK, &blocked_mask, &original_mask) == -1) {
        perror("sigprocmask"); close(server_fd); return EXIT_FAILURE;
    }

    printf("Сервер слушает порт %d (PID=%d)\n", port, (int)getpid());
    fflush(stdout);

    int client_fd = -1;       /* единственное оставленное соединение */
    char buffer[4096];

    /* --- 7. Основной цикл: одно блокирующее ожидание на три типа событий --- */
    for (;;) {
        /* Наборы fd_set пересобираются на каждой итерации:
         * pselect() модифицирует их на месте. */
        fd_set read_fds;
        FD_ZERO(&read_fds);
        FD_SET(server_fd, &read_fds);

        int max_fd = server_fd;
        if (client_fd != -1) {
            FD_SET(client_fd, &read_fds);
            if (client_fd > max_fd) max_fd = client_fd;
        }

        /* Атомарная смена маски: ядро на время сна разблокирует SIGHUP
         * (original_mask) и восстановит blocked_mask после возврата.
         * Именно это отличает pselect() от select(). */
        int ready = pselect(max_fd + 1,
                            &read_fds, NULL, NULL,
                            NULL,               /* ждём бесконечно */
                            &original_mask);

        /* --- 7.1. Сигнал (или ошибка) --- */
        if (ready == -1) {
            if (errno == EINTR) {
                if (was_sighup) {
                    was_sighup = 0;
                    printf("Получен SIGHUP: сервер продолжает работу\n");
                    fflush(stdout);
                }
                continue;
            }
            perror("pselect");   /* фатальная ошибка — выходим из цикла */
            break;
        }

        /* --- 7.2. Новое подключение на серверном сокете --- */
        if (FD_ISSET(server_fd, &read_fds)) {
            int new_fd = accept(server_fd, NULL, NULL);
            if (new_fd == -1) {
                perror("accept");
            } else if (client_fd == -1) {
                /* Первое соединение оставляем открытым. */
                client_fd = new_fd;
                printf("Новое соединение принято (fd=%d), оставлено открытым\n",
                       client_fd);
                fflush(stdout);
            } else {
                /* Остальные закрываем сразу. */
                printf("Новое соединение (fd=%d) отклонено и закрыто\n", new_fd);
                fflush(stdout);
                close(new_fd);
            }
        }

        /* --- 7.3. Данные / EOF / ошибка на клиентском сокете ---
         *        Готовность к чтению ≠ наличие данных:
         *        recv() вернёт >0, 0 (EOF) или -1 (ошибка). */
        if (client_fd != -1 && FD_ISSET(client_fd, &read_fds)) {
            ssize_t received = recv(client_fd, buffer, sizeof(buffer), 0);
            if (received > 0) {
                printf("Получено %zd байт от клиента\n", received);
                fflush(stdout);
            } else if (received == 0) {
                printf("Клиент закрыл соединение (EOF)\n");
                fflush(stdout);
                close(client_fd);
                client_fd = -1;
            } else {
                if (errno != EINTR) {
                    perror("recv");
                    close(client_fd);
                    client_fd = -1;
                }
            }
        }
    }

    /* --- 8. Освобождение ресурсов в обратном порядке создания --- */
    if (client_fd != -1) close(client_fd);
    close(server_fd);
    sigprocmask(SIG_SETMASK, &original_mask, NULL);

    return EXIT_SUCCESS;
}