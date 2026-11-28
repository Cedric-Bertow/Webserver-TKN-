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
static const char* bad_req = "HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\n\r\n";
static const char* not_found = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n";
static const char* any_req = "HTTP/1.1 501\r\nContent-Length: 0\r\n\r\n";
static const char* send_res_bar = "HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\nBar";
static const char* send_res_foo = "HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\nFoo";
static const char* send_res_baz = "HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\nBaz";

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

static int send_full(int conn, const char *msg, size_t len, int flags)
{
    size_t bytes_sent = 0;
    while (bytes_sent < len)
    {
        size_t n = send(conn, msg, len, flags);
        if (n <= 0)
        {
            perror("Error sending message");
            return -1;
            break;
        }
        bytes_sent += n;
    }
    return 0;
}

static int parse_request(int conn,char *request, int length)
{
    regex_t regex;
    int value;
    printf("%s\n", request);
    value = regcomp(&regex, "^[A-Z]+ /[^ ]* HTTP/1\\.1$", REG_EXTENDED);
    if (value != 0)
        perror("Error compiling regular expression");
    char* line_finish = memmem(request, length, line_end, 2);

    if (line_finish != NULL)
    {
        char line[line_finish - request+1];
        snprintf(line, sizeof(line), "%s", request);
        if (regexec(&regex, line, 0, NULL, 0) != 0)
        {
            printf("no match, first line");
            send_full(conn, bad_req, strlen(bad_req), 0);
            regfree(&regex);
            return 0;
        }
    }
    else
    {
        printf("no first line");
        send_full(conn, bad_req, strlen(bad_req), 0);
        regfree(&regex);
        return 0;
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
            send_full(conn, bad_req, strlen(bad_req), 0);
            regfree(&regex);
            return 0;
        }

        size_t line_length = next_line - current_line;

        char c_line[line_length+1];
        memcpy(c_line, current_line, line_length);
        if (regexec(&regex, c_line, 0, NULL, 0) != 0)
        {
            printf("no match, header line");
            send_full(conn, bad_req, strlen(bad_req), 0);
            regfree(&regex);
            return 0;
        }
        current_line = next_line + 2;

    }

    if (strncmp(request, "GET ", 4) == 0)
    {
        char url[17];
        memcpy(url,request , 16);
        url[16] = '\0';
        printf("%s\n", url);
        printf("get erkannt\n");
        if (strcmp(url, "GET /static/foo ") == 0)
            send_full(conn, send_res_foo, strlen(send_res_foo), 0);
        else if (strcmp(url, "GET /static/bar ") == 0)
            send_full(conn, send_res_bar, strlen(send_res_bar), 0);
        else if (strcmp(url, "GET /static/baz ") == 0)
            send_full(conn, send_res_baz, strlen(send_res_baz), 0);
        else
        {
            send_full(conn, not_found, strlen(not_found), 0);
            printf("not found\n");
        }

        return 0;
    }

    send_full(conn, any_req, strlen(any_req), 0);
    return 0;
}

int main(int argc, char const *argv[])
{
    struct sockaddr_storage their_addr;
    socklen_t addr_size;
    char buf[1024];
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


    memset(buf, 0, 1024);
    const int new_connection = accept(sockfd, (struct sockaddr *) &their_addr, &addr_size);
    if (new_connection == -1) perror("ERROR accepting");

    char *start = buf;
    char *look = buf;
    size_t remaining;
    while (1)
    {
        remaining = sizeof(buf) - (start - buf) - 1;
        if (remaining == 0) {
            break;
        }
        int nbytes = recv(new_connection, start, remaining, 0);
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
        start = start + nbytes;
        char *answ ;
        while ((answ = memmem(look, start-look, request_end, 4)) != NULL)
        {
            parse_request(new_connection,look, answ-look+2);
            look = answ + 4;
        }

        if (look == start) {
            start = buf;
            look = buf;
        }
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



