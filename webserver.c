#include <stdio.h>
#include <netdb.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <string.h>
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

int main(int argc, char const *argv[])
{
    struct sockaddr_storage their_addr;
    socklen_t addr_size;
    int new_connection;

    if (argc != 3) {
        fprintf(stderr, "Wrong argument amount: Try calling webserver (IP) (PORT)\n");
        return -1;
    }

    struct sockaddr_in res = derive_sockaddr(argv[1], argv[2]);
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    int optval = 1;
    if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &optval, sizeof optval)) fprintf(stderr, "ERROR IN setsockopt\n");
    if(bind(sockfd, ((struct sockaddr *) &res), sizeof (struct sockaddr_in))) fprintf(stderr, "ERROR IN bind\n");
    if(listen(sockfd, SOMAXCONN)) fprintf(stderr, "ERROR IN listen\n");
    addr_size = sizeof their_addr;

    while (1)
    {
        addr_size = sizeof their_addr;
        new_connection = accept(sockfd, (struct sockaddr *) &their_addr, &addr_size);
        if (new_connection == -1) {

            continue;
        }
        char* reply = "Reply";
        int len, bytes_sent;
        len = strlen(reply);
        bytes_sent = send(new_connection, reply, len, 0);
    }
}

