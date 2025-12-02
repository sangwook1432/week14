#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <syslog.h>
#include <unistd.h>

#define MAXLINE 512
#define LISTEN_BACKLOG 10
#define SYSLOG_TAG "2022310261_echo"

void daemonize();
void *client_handler(void *arg);
int create_listening_socket(long port);

void daemonize() {
    pid_t pid;
    pid = fork();
    if (pid < 0) exit(EXIT_FAILURE);
    if (pid > 0) exit(EXIT_SUCCESS);
    if (setsid() < 0) exit(EXIT_FAILURE);
    if (chdir("/") < 0) exit(EXIT_FAILURE);
    umask(0);
    close(STDIN_FILENO);
    close(STDOUT_FILENO);
    close(STDERR_FILENO);
    int fd = open("/dev/null", O_RDWR);
    if (fd != STDIN_FILENO) exit(EXIT_FAILURE);
    if (dup2(STDIN_FILENO, STDOUT_FILENO) != STDOUT_FILENO) exit(EXIT_FAILURE);
    if (dup2(STDIN_FILENO, STDERR_FILENO) != STDERR_FILENO) exit(EXIT_FAILURE);
}

void *client_handler(void *arg) {
    int conn_fd = *((int *)arg);
    free(arg);                   
    
    pthread_detach(pthread_self());

    char buf[MAXLINE];
    ssize_t n;
    
    struct sockaddr_in peer_addr;
    socklen_t peer_addr_len = sizeof(peer_addr);
    char client_ip[INET_ADDRSTRLEN];
    int client_port = 0;

    if (getpeername(conn_fd, (struct sockaddr *)&peer_addr, &peer_addr_len) == 0) {
        inet_ntop(AF_INET, &peer_addr.sin_addr, client_ip, sizeof(client_ip));
        client_port = ntohs(peer_addr.sin_port);
    } else {
        strcpy(client_ip, "UNKNOWN");
    }

    while ((n = read(conn_fd, buf, MAXLINE)) > 0) {
        if (write(conn_fd, buf, n) != n) {
            syslog(LOG_ERR, "Write error to %s", client_ip);
            break;
        }

        syslog(LOG_INFO, "Echoed %zd bytes to client %s:%d", n, client_ip, client_port);
    }

    close(conn_fd);
    return NULL;
}

int main(int argc, char *argv[]) {
    long port;
    int listenfd;
    int *connfdp;
    struct sockaddr_in client_addr;
    socklen_t client_len;
    char *endptr;
    pthread_t tid;

    if (argc != 2) {
        fprintf(stderr, "Usage: %s <port>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    port = strtol(argv[1], &endptr, 10);
    if (*endptr != '\0') {
        fprintf(stderr, "Invalid port number.\n");
        exit(EXIT_FAILURE);
    }

    daemonize();
    openlog(SYSLOG_TAG, LOG_PID, LOG_USER);
    listenfd = create_listening_socket(port);
    while (1) {
        client_len = sizeof(client_addr);
        connfdp = (int *)malloc(sizeof(int));
        if (connfdp == NULL) {
            syslog(LOG_ERR, "Malloc failed");
            continue;
        }

        *connfdp = accept(listenfd, (struct sockaddr *)&client_addr, &client_len); // [cite: 247]
        if (*connfdp < 0) {
            syslog(LOG_ERR, "Accept failed: %s", strerror(errno));
            free(connfdp);
            continue;
        }

        if (pthread_create(&tid, NULL, client_handler, connfdp) != 0) {
            syslog(LOG_ERR, "Thread creation failed");
            close(*connfdp);
            free(connfdp);
        }
    }

    closelog();
    return 0;
}

int create_listening_socket(long port) {
    int fd;
    struct sockaddr_in socket_address;
    int opt = 1;

    if ((fd = socket(PF_INET, SOCK_STREAM, 0)) < 0) {
        syslog(LOG_EMERG, "Socket creation failed");
        exit(EXIT_FAILURE);
    }

    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    memset(&socket_address, 0, sizeof(socket_address));
    socket_address.sin_family = AF_INET;
    socket_address.sin_addr.s_addr = htonl(INADDR_ANY);
    socket_address.sin_port = htons(port);

    if (bind(fd, (struct sockaddr *)&socket_address, sizeof(socket_address)) < 0) {
        syslog(LOG_EMERG, "Bind failed");
        exit(EXIT_FAILURE);
    }

    if (listen(fd, LISTEN_BACKLOG) < 0) {
        syslog(LOG_EMERG, "Listen failed");
        exit(EXIT_FAILURE);
    }

    return fd;
}