#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <arpa/inet.h>
#include <poll.h> 
#include <time.h>

#define MAX_CLIENTS 64

typedef struct {
    int is_logged_in;
    char id[32];
    char name[64];
} ClientInfo;

void get_current_time(char *time_str) {
    time_t rawtime;
    struct tm *info;
    time(&rawtime);
    info = localtime(&rawtime);
    strftime(time_str, 80, "%Y/%m/%d %I:%M:%S%p", info);
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        printf("Sai cu phap! Su dung: %s <port>\n", argv[0]);
        return 1;
    }

    int port = atoi(argv[1]);
    int listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == -1) return 1;

    int opt = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

    if (bind(listener, (struct sockaddr *)&addr, sizeof(addr)) < 0) return 1;
    if (listen(listener, 5) < 0) return 1;

    printf("Chat Server (poll) dang lang nghe o cong %d...\n", port);


    struct pollfd fds[MAX_CLIENTS];
    ClientInfo clients[MAX_CLIENTS] = {0};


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
                        clients[i].is_logged_in = 0;
                        
                        char *prompt = "Vui long nhap theo cu phap: client_id: client_name\n";
                        send(new_client, prompt, strlen(prompt), 0);
                        printf("Client moi ket noi: %d\n", new_client);
                        break;
                    }
                }
            }
        }


        for (int i = 1; i < MAX_CLIENTS; i++) {
            if (fds[i].fd != -1 && (fds[i].revents & POLLIN)) {
                int n_recv = recv(fds[i].fd, buf, sizeof(buf) - 1, 0);
                
                if (n_recv <= 0) {

                    printf("Client %d da ngat ket noi.\n", fds[i].fd);
                    close(fds[i].fd);
                    fds[i].fd = -1;
                } else {
                    buf[n_recv] = '\0';
                    buf[strcspn(buf, "\r\n")] = 0;


                    if (clients[i].is_logged_in == 0) {
                        char temp_id[32], temp_name[64];
                        if (sscanf(buf, "%31[^:]: %63[^\n]", temp_id, temp_name) == 2) {
                            strcpy(clients[i].id, temp_id);
                            strcpy(clients[i].name, temp_name);
                            clients[i].is_logged_in = 1;
                            
                            char *ok_msg = "Dang nhap thanh cong!\n";
                            send(fds[i].fd, ok_msg, strlen(ok_msg), 0);
                        } else {
                            char *err_msg = "Sai cu phap. Vui long nhap lai: client_id: client_name\n";
                            send(fds[i].fd, err_msg, strlen(err_msg), 0);
                        }
                    } 

                    else {
                        char time_str[80];
                        get_current_time(time_str);
                        
                        char send_buf[2048];
                        snprintf(send_buf, sizeof(send_buf), "%s %s: %s\n", time_str, clients[i].id, buf);
                        for (int j = 1; j < MAX_CLIENTS; j++) {
                            if (fds[j].fd != -1 && fds[j].fd != fds[i].fd && clients[j].is_logged_in == 1) {
                                send(fds[j].fd, send_buf, strlen(send_buf), 0);
                            }
                        }
                    }
                }
            }
        }
    }
    close(listener);
    return 0;
}