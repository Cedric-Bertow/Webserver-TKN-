#include <stdio.h>
#include <netdb.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <string.h>
#include <unistd.h>

static struct sockaddr_in derive_sockaddr(const char *host, const char *port)
{
    struct addrinfo hints = {
        .ai_family = AF_INET,
    };
    struct addrinfo *result_info;

    // Resolve the host (IP address or hostname) into a list of possible addresses.
    int returncode = getaddrinfo(host, port, &hints, &result_info);
    if (returncode)
    {
        fprintf(stderr, "Error parsing host/port\n");
        exit(EXIT_FAILURE);
    }

    // Copy the sockaddr_in structure from the first address in the list
    struct sockaddr_in result = *((struct sockaddr_in *)result_info->ai_addr);

    // Free the allocated memory for the result_info
    freeaddrinfo(result_info);
    return result;
}

int main(int argc, char const *argv[]) {
    const char request_end[] = {'\r','\n','\r','\n'};
    struct sockaddr_storage their_addr;
    socklen_t addr_size;
    char buf[256];
    if (argc != 3) {
        fprintf(stderr, "Wrong argument amount: Try calling webserver (IP) (PORT)\n");
        return -1;
    }

    struct sockaddr_in res = derive_sockaddr(argv[1], argv[2]);
    const int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    const int optval = 1;
    if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &optval, sizeof optval)) fprintf(stderr, "ERROR IN setsockopt\n");
    if(bind(sockfd, ((struct sockaddr *) &res), sizeof (struct sockaddr_in))) perror("ERROR IN bind\n");
    if(listen(sockfd, SOMAXCONN)) fprintf(stderr, "ERROR IN listen\n");
    addr_size = sizeof their_addr;

    const char* rep = "HTTP/1.1 400 Bad Request\r\n\r\n";
    const int len = strlen(rep);
    memset(buf, 0, 256);
    const int new_connection = accept(sockfd, (struct sockaddr *) &their_addr, &addr_size);
    if (new_connection == -1) perror("ERROR accepting");
    char *start = buf;
    char *look = buf;
    while (1) {
        int nbytes = recv(new_connection, start, sizeof(buf), 0);


        if (nbytes <= 0) {
            if (nbytes == 0) {
                printf("Connection closed by client\n");
            }else{
                perror("ERROR reading from socket");
            }break;
        }
        printf("%s",start);
        printf("%s",buf);
        char *answ = memmem(look, strlen(look), request_end, 4);
        if (answ != NULL) {
            send(new_connection, rep, len, 0);
            look = answ + 4;
            }
        start = start + nbytes;
        }close(new_connection);
}

/*
while (1) {
    int nbytes = recv(new_connection, buf, sizeof(buf), 0);
    new_connection = accept(new_connection, (struct sockaddr *) &their_addr, &addr_size);
    if (nbytes <= 0) {
        if (nbytes == 0) {
            printf("Connection closed by client\n");
        }else{
            perror("ERROR reading from socket");
        }break;
    }
    char *start = buf;
    size_t remaining = nbytes - (start - buf);
    char *answ = memmem(start, remaining, "\r\n\r\n", 4);
    while (answ != NULL) {
        send(new_connection, rep, strlen(rep), 0);
        start = (answ + 4);
        remaining = nbytes - (start - buf);
        answ = memmem(start, remaining, "\r\n\r\n", 4);
        }
    }close(new_connection);
*/



