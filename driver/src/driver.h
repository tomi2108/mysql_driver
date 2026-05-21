#ifndef SQL_DRIVER_H_
#define SQL_DRIVER_H_

#include <stdlib.h>

typedef struct {
  char *ip;
  char *port;
  char *username;
  char *password;
  char *db;
} SQL_Connection;

typedef struct {
  int socket;
  u_int8_t protocol_version;
  char *server_version;
  u_int32_t capabilities;
} SQL_Context;

SQL_Context *sql_connect(SQL_Connection connection);

void sql_query(SQL_Context ctx, char *query);

#endif
