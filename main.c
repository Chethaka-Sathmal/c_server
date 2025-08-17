#include <fcntl.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sendfile.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define BUFFER_SIZE 4096
#define PORT 6969
#define BACKLOG 10
#define ROOT_DOC "./public"
#define MAX_CACHE 64

typedef struct {
    int sockfd;
    char *method_p;
    char *fp_p;
    char *fe_p;
} ConnectionArgs;

typedef struct {
    char fp[512];  // file path acts as the unique identifier for each entry
    char *data_p;
    char content_type[32];
    struct stat file_stat;
} CacheEntity;

typedef struct Node {
    struct Node *next;
    struct Node *prev;
    CacheEntity *entity_p;
} Node;

Node *top = NULL;
Node *bottom = NULL;
int cache_stat;  // keeps track of the number of cache entities in cache

void check(const int, const char *);
bool check_conn(const int, const char *);
char *get_method(const char *);
char *get_file_path(const char *);
char *get_file_extention(const char *);
void *handle_connection(void *);
bool is_cached(char *);
int cache_file(char *, char *);
void send_cached_file(int, char *);
Node *create_node(CacheEntity *);
void push(CacheEntity *);
void pop();
void *send_response(const int, const char *, const int, const char *);
void create_header(char *, const int, const char *, const char *, const struct stat);
char *get_contnet_type(const char *);

int main() {
    // create the socket
    int sock_fd;
    check(sock_fd = socket(AF_INET, SOCK_STREAM, 0), "Error creating socket");

    // defing IP address and PORT
    struct sockaddr_in address;
    address.sin_family = AF_INET;
    address.sin_port = htons(PORT);
    address.sin_addr.s_addr = INADDR_ANY;

    int addr_len = sizeof(address);

    // binding the socket
    check(bind(sock_fd, (struct sockaddr *)&address, addr_len), "Error binding socket");

    // listen
    check(listen(sock_fd, BACKLOG), "Erro listening");

    printf("The server is listening on port: %d\n\n", PORT);

    while (true) {
        int conn_sock_fd = accept(sock_fd, (struct sockaddr *)&address, &addr_len);
        if (!check_conn(conn_sock_fd, "Error creating listening socket"))
            // action failed, move on to next connection
            continue;

        char request[BUFFER_SIZE] = {'\0'};  // buffer to hold the request
        if (!check_conn(recv(conn_sock_fd, request, BUFFER_SIZE, 0), "Error reading request to buffer"))
            // action failed, move on to next connection
            continue;

        ConnectionArgs conn_args;
        conn_args.sockfd = conn_sock_fd;
        conn_args.method_p = get_method(request);
        conn_args.fp_p = get_file_path(request);
        conn_args.fe_p = get_file_extention(request);

        // handle_connection((void *)&conn_args);
        pthread_t thread;
        pthread_create(&thread, NULL, handle_connection, (void *)&conn_args);
    }  // while

    close(sock_fd);
    return 0;
}  // main

void check(const int fd, const char *msg) {
    /*
     * Exits the program based on provided value
     */

    if (fd < 0) {
        char buffer[32];
        sprintf(buffer, "%s\nExiting the program\n", msg);
        perror(msg);
        exit(EXIT_FAILURE);
    }
}  // check

bool check_conn(const int conn_fd, const char *msg) {
    /*
     * Return false if action fails
     */

    if (conn_fd < 0) {
        char buffer[32];
        perror(msg);
        return false;
    } else if (conn_fd == 0) {
        // 0 bytes read
        return false;
    }

    return true;
}  // check_conn

char *get_method(const char *request) {
    /*
     *  Returns the method used in the http request
     */

    // creating a copy of the request
    char request_cp[BUFFER_SIZE] = {'\0'};
    strcpy(request_cp, request);

    // return the method
    return strtok(request_cp, " ");
}  // get_method

char *get_file_path(const char *request) {
    /*
     *  Returns the file path of the requested resource
     */

    // creating a copy of the request
    char request_cp[BUFFER_SIZE] = {'\0'};
    strcpy(request_cp, request);

    char *_ = strtok(request_cp, " ");
    return (strtok(NULL, " "));  // return the requested file path
}  // get_file_path

char *get_file_extention(const char *request) {
    /*
     *  Returns the file extension of the requested resource
     */

    // creating a copy of the request
    char request_cp[BUFFER_SIZE] = {'\0'};
    strcpy(request_cp, request);

    char *_ = strtok(request_cp, " ");
    char *file_path_token = strtok(NULL, " ");

    // get the position of the last dot (.)
    // NULL will be return if no postion of dot was found
    return strrchr(file_path_token, '.');
}  // get_file_extention

void *handle_connection(void *args) {
    /*
     *  Process the passed values
     *  Send an appropriate response
     */

    ConnectionArgs *conn_args_p = (ConnectionArgs *)args;
    const char *method_p = conn_args_p->method_p;
    const char *fp_p = conn_args_p->fp_p;
    const char *fe_p = conn_args_p->fe_p;
    const int sockfd = conn_args_p->sockfd;

    if (method_p == NULL || fp_p == NULL) {
        // request has an error
        send_response(sockfd, "./err/400.html", 400, "text/html");
        return NULL;
    }

    char method[16] = {'\0'};
    char file_ext[16] = {'\0'};
    char *file_path = (char *)malloc(strlen(ROOT_DOC) + strlen(fp_p) + 16);  // 16 bytes to include index.html
    char content_type[32] = {'\0'};

    // copy method form request to local array
    strcpy(method, method_p);

    // copy file path from request to local array
    strcpy(file_path, ROOT_DOC);
    strcat(file_path, fp_p);

    if (fe_p == NULL) {
        // no file type specified
        // default to index.html file
        strcpy(file_ext, ".html");
        if (fp_p[strlen(fp_p) - 1] == '/') {
            strcat(file_path, "index.html");
        } else {
            strcat(file_path, "/index.html");
        }
    } else {
        // file path specified
        strcpy(file_ext, fe_p);
    }

    // check for valid method
    if (strcmp(method, "GET") != 0) {
        // the server only provides static files
        // any method other than GET isn't allowed
        send_response(sockfd, "./err/405.html", 405, "text/html");
        return NULL;
    }

    // check for supported content type
    if (get_contnet_type(file_ext) == NULL) {
        // unsupported file type
        send_response(sockfd, "./err/415.html", 415, "text/html");
        return NULL;
    }

    // check whther the request resource exits
    if (access(file_path, F_OK) != 0) {
        // file doesn't exist
        send_response(sockfd, "./err/404.html", 404, "text/html");
        return NULL;
    }

    if (!is_cached(file_path)) {
        cache_file(file_path, file_ext);
    }

    send_cached_file(sockfd, file_path);

    pthread_detach(pthread_self());
    return NULL;
}  // handle_connection

bool is_cached(char *f_path) {
    /**
     * A function that checks whether a file is cached
     */

    if (top == NULL) {
        // queue is empty
        // file doesn't exit in cache
        return false;
    }

    Node *temp = top;
    for (int i = 0; i < MAX_CACHE && temp != NULL; i++) {
        if (strcmp(temp->entity_p->fp, f_path) == 0) {
            // file is cached
            return true;
        }
        temp = temp->next;
    }

    return false;  // if not found in cache
}

int cache_file(char *f_path, char *content_type) {
    /**
     * Insert the given file into cache
     */

    int file_fd = open(f_path, O_RDONLY);
    struct stat file_stat;

    if (fstat(file_fd, &file_stat) < 0) {
        close(file_fd);
        return -1;
    }

    // allocate memory to hold resource data
    char *data_p = (char *)malloc(file_stat.st_size);
    if (data_p == NULL) {  // Check if malloc failed
        perror("malloc failed\n");
        close(file_fd);
        return -1;
    }

    // read resource into allocated memory
    ssize_t bytes_read = read(file_fd, data_p, file_stat.st_size);
    if (bytes_read != file_stat.st_size) {
        perror("read failed\n");
        free(data_p);
        data_p = NULL;
        close(file_fd);
        return -1;
    }

    CacheEntity *cache_entry_p = (CacheEntity *)malloc(sizeof(CacheEntity));
    cache_entry_p->data_p = data_p;
    cache_entry_p->file_stat = file_stat;
    strcpy(cache_entry_p->fp, f_path);
    strcpy(cache_entry_p->content_type, content_type);

    if (cache_stat >= MAX_CACHE) {
        // cache is full
        // remove the last node
        pop();
    } else {
        cache_stat++;
    }

    push(cache_entry_p);
}

void send_cached_file(int sockfd, char *f_path) {
    /**
     * Send the file from cache
     */

    Node *temp;
    for (temp = top; (strcmp(temp->entity_p->fp, f_path) != 0); temp = temp->next);
    if (!temp) {
        fprintf(stderr, "Error: file %s not found in cache\n", f_path);
        return;
    }

    CacheEntity *entity_p = temp->entity_p;
    char header[BUFFER_SIZE];

    create_header(header, 200, "OK", entity_p->content_type, entity_p->file_stat);
    send(sockfd, header, strlen(header), 0);

    off_t offset = 0;
    while (offset < entity_p->file_stat.st_size) {
        ssize_t sent = send(sockfd, entity_p->data_p + offset, entity_p->file_stat.st_size - offset, 0);
        if (sent <= 0) {
            perror("send failed\n");
            close(sockfd);
            break;
        }
        offset += sent;  // Move the offset forward
    }
}

Node *create_node(CacheEntity *entity_p) {
    Node *new_node = (Node *)malloc(sizeof(Node));
    if (new_node == NULL) {
        perror("Error creating node\nReturn 'NULL'\n");
        return NULL;
    }

    new_node->entity_p = entity_p;
    new_node->next = NULL;
    new_node->prev = NULL;

    return new_node;
}

void push(CacheEntity *entity_p) {
    Node *new_node = create_node(entity_p);

    if (top == NULL) {
        // queue is empty
        top = new_node;
        bottom = new_node;
        return;
    }
    new_node->next = top;
    top->prev = new_node;
    top = new_node;
}

void pop() {
    if (top == NULL || bottom == NULL) {
        // linked list is empty
        return;
    }

    Node *temp = bottom;
    bottom = bottom->prev;
    bottom->next = NULL;

    free(temp->entity_p->data_p);
    free(temp);
}

void *send_response(const int sockfd, const char *fp, const int code, const char *ct) {  // ct -> content type
    /*
     *  Send an appropriate response
     */

    char header[256];
    int opened_fd;
    struct stat file_stat;
    char msg[64] = "OK";  // Default to "OK"

    int status_code = code;

    opened_fd = open(fp, O_RDONLY);
    if (opened_fd < 0) {
        // error opening file
        // server error
        opened_fd = open("./err/500.html", O_RDONLY);
        status_code = 500;
        strcpy(msg, "Internal Server Error");
    } else {
        switch (code) {
            case 200:
                strcpy(msg, "OK");
                break;
            case 400:
                strcpy(msg, "Bad Request");
                break;
            case 404:
                strcpy(msg, "Not Found");
                break;
            case 405:
                strcpy(msg, "Method Not Allowed");
                break;
            case 415:
                strcpy(msg, "Unsupported Media Type");
                break;
            case 500:
                strcpy(msg, "Internal Server Error");
                break;
        }
    }

    fstat(opened_fd, &file_stat);
    create_header(header, status_code, msg, ct, file_stat);

    send(sockfd, header, strlen(header), 0);

    off_t offset = 0;
    while (offset < file_stat.st_size) {
        ssize_t sent = sendfile(sockfd, opened_fd, &offset, BUFFER_SIZE);
        if (sent <= 0) {
            perror("sendfile failed\n");
            break;
        }
    }

    close(opened_fd);
    close(sockfd);
    return NULL;
}  // send_response

void create_header(char *buffer, const int code, const char *msg, const char *ct, const struct stat fs) {
    /*
     *  Dynamically create the response header with status line
     */

    sprintf(buffer,
            "HTTP/1.1 %d %s\r\n"
            "Contnet-Type: %s\r\n"
            "Content-Length: %ld\r\n"
            "Connection: close\r\n"
            "\r\n",
            code, msg, ct, fs.st_size);
}  // create_header

char *get_contnet_type(const char *ext) {
    /*
     *  Return the content type (MIME type) for the response header
     *  Based on the extention type
     */

    if (strcmp(ext, ".html") == 0)
        return "text/html";
    if (strcmp(ext, ".css") == 0)
        return "text/css";
    if (strcmp(ext, ".js") == 0)
        return "application/javascript";
    if (strcmp(ext, ".png") == 0)
        return "image/png";
    if (strcmp(ext, ".jpeg") == 0)
        return "image/jpeg";
    if (strcmp(ext, ".jpg") == 0)
        return "image/jpg";
    if (strcmp(ext, ".mp4") == 0)
        return "video/mp4";
    if (strcmp(ext, ".webm") == 0)
        return "video/webm";
    if (strcmp(ext, ".ogg") == 0)
        return "video/ogg";
    if (strcmp(ext, ".avi") == 0)
        return "video/x-msvideo";
    if (strcmp(ext, ".mpeg") == 0)
        return "video/mpeg";
    return NULL;  // return NULL for unsupported content type
}  // get_contnet_type
