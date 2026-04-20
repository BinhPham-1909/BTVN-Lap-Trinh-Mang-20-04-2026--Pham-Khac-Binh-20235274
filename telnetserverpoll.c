#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <arpa/inet.h>
#include <poll.h>

#define MAX_CLIENTS 64

typedef struct {
    int is_auth; 
} TelnetClient;

int check_login(char *credentials) {
    FILE *f = fopen("database.txt", "r");
    if (!f) return 0;

    char line[256];
    int matched = 0;
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (strcmp(line, credentials) == 0) {
            matched = 1;
            break;
        }
    }
    fclose(f);
    return matched;
}

int main(int argc, char *argv[]) {
    if (argc != 2) return 1;

    int port = atoi(argv[1]);
    int listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == -1) return 1;

    int opt = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

    bind(listener, (struct sockaddr *)&addr, sizeof(addr));
    listen(listener, 5);

    printf("Telnet Server (poll) dang lang nghe o cong %d...\n", port);


    struct pollfd fds[MAX_CLIENTS];
    TelnetClient clients[MAX_CLIENTS] = {0};

    for (int i = 0; i < MAX_CLIENTS; i++) {
        fds[i].fd = -1;
    }

    fds[0].fd = listener;
    fds[0].events = POLLIN;

    char buf[1024];

    while (1) {
        int ret = poll(fds, MAX_CLIENTS, -1);
        if (ret < 0) break;


        if (fds[0].revents & POLLIN) {
            int new_client = accept(listener, NULL, NULL);
            if (new_client != -1) {
                for (int i = 1; i < MAX_CLIENTS; i++) {
                    if (fds[i].fd == -1) {
                        fds[i].fd = new_client;
                        fds[i].events = POLLIN;
                        clients[i].is_auth = 0;
                        
                        char *prompt = "Vui long nhap tai khoan (user pass): ";
                        send(new_client, prompt, strlen(prompt), 0);
                        break;
                    }
                }
            }
        }


        for (int i = 1; i < MAX_CLIENTS; i++) {
            if (fds[i].fd != -1 && (fds[i].revents & POLLIN)) {
                int n_recv = recv(fds[i].fd, buf, sizeof(buf) - 1, 0);
                
                if (n_recv <= 0) {
                    close(fds[i].fd);
                    fds[i].fd = -1;
                } else {
                    buf[n_recv] = '\0';
                    buf[strcspn(buf, "\r\n")] = 0; 


                    if (clients[i].is_auth == 0) {
                        if (check_login(buf)) {
                            clients[i].is_auth = 1;
                            char *ok_msg = "Dang nhap thanh cong! Moi nhap lenh:\n> ";
                            send(fds[i].fd, ok_msg, strlen(ok_msg), 0);
                        } else {
                            char *err_msg = "Loi dang nhap. Vui long thu lai:\n";
                            send(fds[i].fd, err_msg, strlen(err_msg), 0);
                        }
                    } 

                    else {
                        char command[1200];
                        snprintf(command, sizeof(command), "%s > out.txt 2>&1", buf); 
                        system(command);

                        FILE *f = fopen("out.txt", "r");
                        if (f) {
                            char file_buf[2048];
                            int bytes_read;
                            while ((bytes_read = fread(file_buf, 1, sizeof(file_buf), f)) > 0) {
                                send(fds[i].fd, file_buf, bytes_read, 0);
                            }
                            fclose(f);
                        }
                        char *prompt = "\n> ";
                        send(fds[i].fd, prompt, strlen(prompt), 0);
                    }
                }
            }
        }
    }
    close(listener);
    return 0;
}