#define USE_STR_VIEW_UTIL
#define USE_STR_BUILDER_UTIL
#define USE_DYN_ARR_UTIL
#include "utils.h"

#include <arpa/inet.h>
#include <stdbool.h>
#include <string.h>
#include <unistd.h>

#define BUFFER_SIZE 4096

typedef dyn_arr(str_builder) sb_arr;

typedef enum {
  HTTP_OK = 200,
  HTTP_CREATED = 201,
  HTTP_NO_CONTENT = 204,
  HTTP_BAD_REQUEST = 400,
  HTTP_NOT_FOUND = 404,
  HTTP_INTERNAL_SERVER_ERROR = 500
} HttpStatus;

typedef struct {
  str_view method;
  str_view path;
} Request;

typedef struct {
  HttpStatus status_code;
  const char* content_type;

  sb_arr headers;
  str_builder body;
} Response;

#define CONTENT_TYPE_PLAIN "text/plain"
#define CONTENT_TYPE_HTML "text/html"
#define CONTENT_TYPE_JSON "application/json"

bool route_match(
  const char* expected_method,
  const char* expected_path,
  str_view got_method,
  str_view got_path
) {
  return (
    str_view_eq_cstr(got_method, expected_method) &&
    str_view_eq_cstr(got_path, expected_path)
  );
}

int is_not_space(int c) {
  return c != ' ';
}

const char* http_status_text(HttpStatus code) {
  switch (code) {
    case HTTP_OK: return "OK";
    case HTTP_CREATED: return "Created";
    case HTTP_NO_CONTENT: return "No Content";
    case HTTP_BAD_REQUEST: return "Bad Request";
    case HTTP_NOT_FOUND: return "Not Found";
    case HTTP_INTERNAL_SERVER_ERROR: return "Internal Server Error";
    default: return "OK";
  }
}

void response_header(
  Response* res,
  const char* key,
  const char* value
) {
  str_builder header = {0};

  str_builder_append_cstr(&header, key);
  str_builder_append_cstr(&header, ": ");
  str_builder_append_cstr(&header, value);

  da_push(&res->headers, header);
}

void response_clear_headers(Response* res) {
  for (usz i = 0; i < res->headers.count; ++i) {
    str_builder_free(&res->headers.data[i]);
  }

  da_free(&res->headers);
}

void response_body(
  Response* res,
  const char* body
) {
  str_builder_append_cstr(&res->body, body);
}

void response_text(
  Response* res,
  const char* text
) {
  response_body(res, text);
  res->content_type = CONTENT_TYPE_PLAIN;
}

void response_html(
  Response* res,
  const char* html
) {
  response_body(res, html);
  res->content_type = CONTENT_TYPE_HTML;
}

void response_json(
  Response* res,
  const char* json
) {
  response_body(res, json);
  res->content_type = CONTENT_TYPE_JSON;
}

#define __ROUTE(route_method, route_path, reqname, resname, body) \
  else if (route_match(                                           \
    (route_method),                                               \
    (route_path),                                                 \
    ___request.method,                                            \
    ___request.path                                               \
  )) {                                                            \
    Request* reqname = &___request;                               \
    Response* resname = &___response;                             \
    body                                                          \
  }

#define GET(path, req, res, body) \
  __ROUTE("GET", path, req, res, body)

#define POST(path, req, res, body) \
  __ROUTE("POST", path, req, res, body)

#define PUT(path, req, res, body) \
  __ROUTE("PUT", path, req, res, body)

#define PATCH(path, req, res, body) \
  __ROUTE("PATCH", path, req, res, body)

#define DELETE(path, req, res, body) \
  __ROUTE("DELETE", path, req, res, body)

#define OPTIONS(path, req, res, body) \
  __ROUTE("OPTIONS", path, req, res, body)

#define HEAD(path, req, res, body) \
  __ROUTE("HEAD", path, req, res, body)

#define SERVE(PORT, ...)                                                     \
do {                                                                         \
  int server_fd = socket(AF_INET, SOCK_STREAM, 0);                           \
                                                                             \
  if (server_fd < 0) {                                                       \
    perror("socket");                                                        \
    exit(1);                                                                 \
  }                                                                          \
                                                                             \
  int opt = 1;                                                               \
                                                                             \
  setsockopt(                                                                \
    server_fd,                                                               \
    SOL_SOCKET,                                                              \
    SO_REUSEADDR,                                                            \
    &opt,                                                                    \
    sizeof(opt)                                                              \
  );                                                                         \
                                                                             \
  struct sockaddr_in addr = {                                                \
    .sin_family = AF_INET,                                                   \
    .sin_addr.s_addr = INADDR_ANY,                                           \
    .sin_port = htons(PORT)                                                  \
  };                                                                         \
                                                                             \
  if (bind(server_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {          \
    perror("bind");                                                          \
    close(server_fd);                                                        \
    exit(1);                                                                 \
  }                                                                          \
                                                                             \
  if (listen(server_fd, 16) < 0) {                                           \
    perror("listen");                                                        \
    close(server_fd);                                                        \
    exit(1);                                                                 \
  }                                                                          \
                                                                             \
  printf("Listening on port %d\n", PORT);                                    \
                                                                             \
  while (true) {                                                             \
    int client_fd = accept(server_fd, NULL, NULL);                           \
                                                                             \
    if (client_fd < 0) {                                                     \
      perror("accept");                                                      \
      continue;                                                              \
    }                                                                        \
                                                                             \
    str_builder buffer = {0};                                                \
                                                                             \
    while (true) {                                                           \
      char chunk[BUFFER_SIZE];                                               \
                                                                             \
      ssize_t n = read(client_fd, chunk, sizeof(chunk));                     \
                                                                             \
      if (n <= 0) {                                                          \
        break;                                                               \
      }                                                                      \
                                                                             \
      str_builder_append_bytes(&buffer, chunk, (usz)n);                      \
                                                                             \
      if (strstr(buffer.data, "\r\n\r\n")) {                                 \
        break;                                                               \
      }                                                                      \
    }                                                                        \
                                                                             \
    str_view req_sv = str_builder_view(&buffer);                             \
                                                                             \
    str_view method_sv = str_view_chop_while(                                \
      &req_sv,                                                               \
      is_not_space                                                           \
    );                                                                       \
                                                                             \
    str_view_chop_left(&req_sv, 1);                                          \
                                                                             \
    str_view path_sv = str_view_chop_while(                                  \
      &req_sv,                                                               \
      is_not_space                                                           \
    );                                                                       \
                                                                             \
    Request ___request = {                                                   \
      .method = method_sv,                                                   \
      .path = path_sv                                                        \
    };                                                                       \
                                                                             \
    Response ___response = {                                                 \
      .status_code = HTTP_OK                                                 \
    };                                                                       \
                                                                             \
    response_body(&___response, "");                                         \
                                                                             \
    if (false) {}                                                            \
    __VA_ARGS__                                                              \
    else {                                                                   \
      ___response.status_code = HTTP_NOT_FOUND;                              \
      response_text(&___response, "Not Found");                              \
    }                                                                        \
    response_header(&___response, "Content-Type", ___response.content_type); \
                                                                             \
    str_builder out = {0};                                                   \
                                                                             \
    char status_line[256];                                                   \
                                                                             \
    snprintf(                                                                \
      status_line,                                                           \
      sizeof(status_line),                                                   \
      "HTTP/1.1 %d %s\r\n",                                                  \
      ___response.status_code,                                               \
      http_status_text(___response.status_code)                              \
    );                                                                       \
                                                                             \
    str_builder_append_cstr(&out, status_line);                              \
                                                                             \
    for (usz i = 0; i < ___response.headers.count; ++i) {                    \
      str_builder_append_sb(                                                 \
        &out,                                                                \
        &___response.headers.data[i]                                         \
      );                                                                     \
                                                                             \
      str_builder_append_cstr(&out, "\r\n");                                 \
    }                                                                        \
                                                                             \
    char content_length[128];                                                \
                                                                             \
    snprintf(                                                                \
      content_length,                                                        \
      sizeof(content_length),                                                \
      "Content-Length: %zu\r\n",                                             \
      ___response.body.count                                                 \
    );                                                                       \
                                                                             \
    str_builder_append_cstr(&out, content_length);                           \
    str_builder_append_cstr(&out, "\r\n");                                   \
                                                                             \
    str_builder_append_sb(&out, &___response.body);                          \
                                                                             \
    write(client_fd, out.data, out.count);                                   \
                                                                             \
    for (usz i = 0; i < ___response.headers.count; ++i) {                    \
      str_builder_free(&___response.headers.data[i]);                        \
    }                                                                        \
                                                                             \
    da_free(&___response.headers);                                           \
                                                                             \
    str_builder_free(&___response.body);                                     \
    str_builder_free(&out);                                                  \
    str_builder_free(&buffer);                                               \
                                                                             \
    close(client_fd);                                                        \
  }                                                                          \
                                                                             \
  close(server_fd);                                                          \
} while (0)
