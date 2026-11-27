#include <stdio.h>
#include <netdb.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <string.h>
#include <unistd.h>
#include <regex.h>

static const char request_end[] = {'\r','\n','\r','\n'};
static const char line_end[] = {'\r','\n'};
const char* bad_req = "HTTP/1.1 400 Bad Request\r\n\r\n";
const char* get_req = "HTTP/1.1 404 \r\n\r\n";
const char* any_req = "HTTP/1.1 501 \r\n\r\n";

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

int parse_request(int conn,char *request, int length)
{
    regex_t regex;
    int value;
    printf("%s\n", request);
    value = regcomp(&regex, "^[A-Z]+ /[^ ]* HTTP/1\\.[0-1]$", REG_EXTENDED);
    if (value != 0)
        perror("Error compiling regular expression");
    char* line_finish = memmem(request, length, line_end, 2);

    if (line_finish != NULL)
    {
        char line[line_finish - request+1];
        snprintf(line, sizeof line, "%s", request);
        printf("%s\n", line);

        if (regexec(&regex, line, 0, NULL, 0) != 0)
        {
            printf("no match, first line");
            send(conn, bad_req, strlen(bad_req), 0);
            regfree(&regex);
            return -1;
        }
    }
    else
    {
        printf("no first line");
        send(conn, bad_req, strlen(bad_req), 0);
        regfree(&regex);
        return -1;
    }
    value = regcomp(&regex, "[a-zA-Z]*: .+$", REG_EXTENDED);
    if (value != 0)
        perror("Error compiling regular expression");
    char* current_line = line_finish+2;

    char* request_finish = request + length;
    while (current_line < request_finish)
    {
        char* next_line = memmem(current_line, request_finish-current_line, line_end, 2);
        if (next_line == NULL)
        {
            printf("no line");
            send(conn, bad_req, strlen(bad_req), 0);
            regfree(&regex);
            return -1;
        }

        size_t line_length = next_line - current_line;

        char c_line[line_length+1];
        memcpy(c_line, current_line, line_length);
        if (regexec(&regex, c_line, 0, NULL, 0) != 0)
        {
            printf("no match, header line");
            send(conn, bad_req, strlen(bad_req), 0);
            regfree(&regex);
            return -1;
        }
        current_line = next_line + 2;

    }

    if (strncmp(request, "GET", 3) == 0)
    {
        send(conn, get_req, strlen(get_req), 0);
        return 0;
    }

    send(conn, any_req, strlen(any_req), 0);
    return 0;
}

int main(int argc, char const *argv[])
{
    struct sockaddr_storage their_addr;
    socklen_t addr_size;
    char buf[256];
    if (argc != 3)
    {
        fprintf(stderr, "Wrong argument amount: Try calling webserver (IP) (PORT)\n");
        return -1;
    }

    struct sockaddr_in res = derive_sockaddr(argv[1], argv[2]);
    const int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    const int optval = 1;
    if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &optval, sizeof optval))
        perror("ERROR IN setsockopt\n");
    if(bind(sockfd, ((struct sockaddr *) &res), sizeof (struct sockaddr_in)))
        perror("ERROR IN bind\n");
    if(listen(sockfd, SOMAXCONN))
        perror("ERROR IN listen\n");
    addr_size = sizeof their_addr;


    memset(buf, 0, 256);
    const int new_connection = accept(sockfd, (struct sockaddr *) &their_addr, &addr_size);
    if (new_connection == -1) perror("ERROR accepting");

    char *start = buf;
    char *look = buf;
    while (1)
    {
        int nbytes = recv(new_connection, start, sizeof(buf), 0);


        if (nbytes <= 0)
        {
            if (nbytes == 0)
            {
                printf("Connection closed by client\n");
            }else
            {
                perror("ERROR reading from socket");
            }break;
        }

        char *answ = memmem(look, strlen(look), request_end, 4);
        if (answ != NULL)
        {
            parse_request(new_connection,look, answ-look+2);
            look = answ + 4;
        }
        start = start + nbytes;
    }
    close(new_connection);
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



