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
static const char* created_res = "HTTP/1.1 201 Created\r\nContent-Length: 0\r\n\r\n";
static const char* nc_res = "HTTP/1.1 204 No Content\r\nContent-Length: 0\r\n\r\n";
static const char* forbidden = "HTTP/1.1 203 Forbidden\r\nContent-Length: 0\r\n\r\n";
static const char* send_res_bar = "HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\nBar";
static const char* send_res_foo = "HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\nFoo";
static const char* send_res_baz = "HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\nBaz";


typedef struct
{
    char path_name[256];
    char data[256];
} Ressource;

int set_data(Ressource res[], int *size, const char *path, char *data, long data_length)
{
    for (int i=0; i<*size; i++)
    {
        if (strcmp(path, res[i].path_name) == 0)
        {
            memcpy(res[i].data, data,data_length);
            res[i].data[data_length] = '\0';
            return 0;

        }
    }
    strcpy(res[*size].path_name, path);
    memcpy(res[*size].data, data,data_length);
    (*size)++;
    return 1;
}

int delete_res(Ressource res[], int *size, char *path)
{
    int index = -1;
    for (int i=0; i<*size; i++)
    {
        if (strcmp(path, res[i].path_name) == 0)
        {
            index = i;
        }
    }
    if (index != -1)
    {
        for (int i = index; i < *size; i++)
        {
            res[i] = res[i + 1];
        }
    }
    else
        return 1;
    (*size)--;
    return 0;
}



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
        }
        bytes_sent += n;
    }
    return 0;
}

static int parse_request(int conn,char *request, int length, long content_length, Ressource res[], int *size)
{
    regex_t regex;
    int value;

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
    regfree(&regex);
    value = regcomp(&regex, "^[a-zA-Z0-9-]+: .+$", REG_EXTENDED);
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

        if (current_line - next_line == 0)
        {
            current_line += 2;
            break;
        }


        size_t line_length = next_line - current_line;

        char c_line[line_length+1];
        memcpy(c_line, current_line, line_length);
        c_line[line_length] = '\0';
        if (regexec(&regex, c_line, 0, NULL, 0) != 0)
        {
            printf("no match, header line");
            send_full(conn, bad_req, strlen(bad_req), 0);
            regfree(&regex);
            return 0;
        }
        current_line = next_line + 2;

    }
    char* start_url = memmem(request,line_finish-request, "/", 1);
    char *end_url = memmem(request,line_finish-request, "HTTP/", 5);
    const size_t length_url = end_url - start_url-1;
    char url[length_url+1];
    url[length_url] = '\0';
    printf("%ld\n",length_url);
    memcpy(url, start_url, length_url);
    if (strncmp(request, "PUT ", 4) == 0)
    {
        regfree(&regex);
        regcomp(&regex, "^/dynamic/.*", REG_EXTENDED);

        if (regexec(&regex, url, 0, NULL, 0) == 0)
        {
            const int status =set_data(res, size, url, current_line,content_length);
            if  (status == 0)
            {
                send_full(conn, nc_res,strlen(nc_res),0);
            }
            if (status == 1)
            {
                send_full(conn, created_res,strlen(created_res),0);
            }
        }
        else
        {
            send_full(conn,forbidden,strlen(forbidden),0);
        }
        regfree(&regex);
        return 0;
    }
    regfree(&regex);
    if (strncmp(request, "DELETE ", 7) == 0)
    {
        if ((strncmp(url, "/dynamic/", 9) == 0))
        {
            if (delete_res(res, size, url) == 0)
            {
                send_full(conn, nc_res,strlen(nc_res),0);

                return 0;
            }
            send_full(conn, not_found,strlen(not_found),0);
            return 0;

        }

        send_full(conn, forbidden,strlen(forbidden),0);
        return 0;


    }

    if (strncmp(request, "GET ", 4) == 0)
    {
        printf("%s\n", url);
        if (strcmp(url, "/static/foo") == 0)
            send_full(conn, send_res_foo, strlen(send_res_foo), 0);
        else if (strcmp(url, "/static/bar") == 0)
            send_full(conn, send_res_bar, strlen(send_res_bar), 0);
        else if (strcmp(url, "/static/baz") == 0)
            send_full(conn, send_res_baz, strlen(send_res_baz), 0);
        else if (strncmp(url, "/dynamic/", 9) == 0)
        {

            for (int i=0; i<*size; i++)
            {
                if (strcmp(url, res[i].path_name) == 0)
                {
                    char *ok = "HTTP/1.1 200 OK\r\nContent-Length: ";
                    send_full(conn, ok, strlen(ok), 0);
                    char len[20];
                    snprintf(len, sizeof(len), "%ld", strlen(res[i].data));
                    send_full(conn, len, strlen(len), 0);
                    send_full(conn, "\r\n\r\n", 4, 0);
                    send_full(conn, res[i].data, strlen(res[i].data), 0);
                    return 0;
                }
            }
            send_full(conn, not_found, strlen(not_found), 0);
            return 0;
        }

        else
        {
            send_full(conn, not_found, strlen(not_found), 0);
        }

        return 0;
    }
    printf("%s\n", request);
    send_full(conn, any_req, strlen(any_req), 0);
    return 0;
}

int main(int argc, char const *argv[])
{
    struct sockaddr_storage their_addr;
    socklen_t addr_size;
    char buf[8192];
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


    memset(buf, 0, 8192);
    const int new_connection = accept(sockfd, (struct sockaddr *) &their_addr, &addr_size);
    if (new_connection == -1) perror("ERROR accepting");

    char *start = buf;
    char *look = buf;
    size_t remaining;
    Ressource dynamic_resources[100];
    int size = 0;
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
        char *answ;
        while ((answ = memmem(look, start-look, request_end, 4)) != NULL)
        {
            long content_length = 0;
            char *len_header = memmem(look, answ-look, "Content-Length:", 15);
            if (len_header != NULL)
            {
                char* val = len_header + 15;
                while (val < answ && (*val == ' ' || *val == '\t'))
                {
                    val++;
                }
                content_length = strtol(val, NULL, 10);
            }
            size_t total_expected_length = answ - look + 4 + content_length;
            if ((size_t) (start-look) < total_expected_length)
            {
                break;
            }
            parse_request(new_connection,look, total_expected_length, content_length, dynamic_resources, &size);
            look += total_expected_length;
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



