#include "driver.h"
#include "lib/buffer.h"
#include "lib/connection.h"
#include "lib/packet.h"
#include <openssl/sha.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

// Use the improved version of Old Password Authentication.
#define CLIENT_LONG_PASSWORD 1
// Send found rows instead of affected rows in EOF_Packet.
#define CLIENT_FOUND_ROWS 2
// Get all column flags.
#define CLIENT_LONG_FLAG 4
// Database (schema) name can be specified on connect in Handshake Response
// Packet.
#define CLIENT_CONNECT_WITH_DB 8
// DEPRECATED: Don't allow database.table.column.
#define CLIENT_NO_SCHEMA 16
// Compression protocol supported.
#define CLIENT_COMPRESS 32
// Special handling of ODBC behavior.
#define CLIENT_ODBC 64
// Can use LOAD DATA LOCAL.
#define CLIENT_LOCAL_FILES 128
// Ignore spaces before '('.
#define CLIENT_IGNORE_SPACE 256
// New 4.1 protocol.
#define CLIENT_PROTOCOL_41 512
// This is an interactive client.
#define CLIENT_INTERACTIVE 1024
// Use SSL encryption for the session.
#define CLIENT_SSL 2048
// Client only flag.
#define CLIENT_IGNORE_SIGPIPE 4096
// Client knows about transactions.
#define CLIENT_TRANSACTIONS 8192
// DEPRECATED: Old flag for 4.1 protocol
#define CLIENT_RESERVED 16384
// DEPRECATED: Old flag for 4.1 authentication \ CLIENT_SECURE_CONNECTION.
#define CLIENT_RESERVED2 32768
// Enable/disable multi-stmt support.
#define CLIENT_MULTI_STATEMENTS (1UL << 16)
// Enable/disable multi-results.
#define CLIENT_MULTI_RESULTS (1UL << 17)
// Multi-results and OUT parameters in PS-protocol.
#define CLIENT_PS_MULTI_RESULTS (1UL << 18)
// Client supports plugin authentication.
#define CLIENT_PLUGIN_AUTH (1UL << 19)
// Client supports connection attributes.
#define CLIENT_CONNECT_ATTRS (1UL << 20)
// Enable authentication response packet to be larger than 255 bytes.
#define CLIENT_PLUGIN_AUTH_LENENC_CLIENT_DATA (1UL << 21)
// Don't close the connection for a user account with expired password.
#define CLIENT_CAN_HANDLE_EXPIRED_PASSWORDS (1UL << 22)
// Capable of handling server state change information.
#define CLIENT_SESSION_TRACK (1UL << 23)
// Client no longer needs EOF_Packet and will use OK_Packet instead.
#define CLIENT_DEPRECATE_EOF (1UL << 24)
// The client can handle optional metadata information in the resultset.
#define CLIENT_OPTIONAL_RESULTSET_METADATA (1UL << 25)
// Compression protocol extended to support zstd compression method.
#define CLIENT_ZSTD_COMPRESSION_ALGORITHM (1UL << 26)
// Support optional extension for query parameters into the COM_QUERY and
// COM_STMT_EXECUTE packets.
#define CLIENT_QUERY_ATTRIBUTES (1UL << 27)
// Support Multi factor authentication
#define MULTI_FACTOR_AUTHENTICATION (1UL << 28)
// This flag will be reserved to extend the 32bit capabilities structure to
// 64bits.
#define CLIENT_CAPABILITY_EXTENSION (1UL << 29)
// Verify server certificate.
#define CLIENT_SSL_VERIFY_SERVER_CERT (1UL << 30)
// Don't reset the options after an unsuccessful connect.
#define CLIENT_REMEMBER_OPTIONS (1UL << 31)

u_int32_t get_capabilities() {
  u_int32_t flags = 0x0;
  flags |= CLIENT_CONNECT_WITH_DB;
  return flags;
}

bool has_capability(u_int32_t capabilities, unsigned long flag) {
  return (capabilities & flag) > 0x00;
}

char *get_scramble(char *part1, char *part2) {
  t_buffer *b = buffer_create();
  buffer_add(b, part1, 8);
  buffer_add(b, part2, 13);
  char *s = buffer_read_string(b, b->size);
  buffer_destroy(b);
  return s;
}

char *get_auth_response(char *password, char *scramble) {
  uint8_t scramble_len = 8 + 13;
  uint8_t hash1[SHA_DIGEST_LENGTH];                 // SHA1(password)
  uint8_t hash2[SHA_DIGEST_LENGTH];                 // SHA1(SHA1(password))
  uint8_t concat[SHA_DIGEST_LENGTH + scramble_len]; // scramble + hash2
  uint8_t hash3[SHA_DIGEST_LENGTH];                 // SHA1(scramble + hash2)
  SHA1((const uint8_t *)password, strlen(password), hash1);
  SHA1(hash1, SHA_DIGEST_LENGTH, hash2);
  memcpy(concat, scramble, scramble_len);
  memcpy(concat + scramble_len, hash2, SHA_DIGEST_LENGTH);
  SHA1(concat, scramble_len + SHA_DIGEST_LENGTH, hash3);

  t_buffer *b = buffer_create();
  for (size_t i = 0; i < SHA_DIGEST_LENGTH; i++) {
    uint8_t byte = hash1[i] ^ hash3[i];
    buffer_add(b, &byte, 1);
  }

  char *auth_response = buffer_read_string(b, b->size);
  buffer_destroy(b);
  return auth_response;
}

t_packet *handshake_response(SQL_Connection conn, char *scramble) {
  t_packet *packet = packet_create();
  u_int32_t capabilities = get_capabilities();
  char *auth_response = get_auth_response(conn.password, scramble);

  packet_add_uint16(packet, capabilities);

  // max packet size
  packet_add_uint8(packet, 0xFF);
  packet_add_uint8(packet, 0xFF);
  packet_add_uint8(packet, 0xFF);

  packet_add_null_string(packet, conn.username);
  packet_add_null_string(packet, auth_response);
  packet_add_null_string(packet, conn.db);

  free(auth_response);
  return packet;
}

SQL_Context *sql_connect(SQL_Connection conn) {
  int socket = connection_create_client(conn.ip, conn.port);
  t_packet *hs = packet_recieve(socket);

  SQL_Context *ctx = malloc(sizeof(SQL_Context));
  if (!ctx)
    return NULL;

  u_int8_t protocol_version = packet_read_uint8(hs);
  char *server_version = packet_read_null_string(hs);
  packet_read_uint32(hs); // thread id
  char *auth_plugin_data_1 = packet_read_fixed_string(hs, 8);
  packet_read_uint8(hs); // filler
  u_int16_t capability_flags_1 = packet_read_uint16(hs);
  packet_read_uint8(hs);  // charset
  packet_read_uint16(hs); // status_flags
  u_int16_t capability_flags_2 = packet_read_uint16(hs);
  u_int32_t capabilities = (capability_flags_2 << 16) | capability_flags_1;

  // check CLIENT_CONNECT_WITH_DB ?
  if (!has_capability(capabilities, CLIENT_PLUGIN_AUTH)) {
    // TODO: Err?
    free(ctx);
    return NULL;
  }

  packet_read_uint8(hs);     // auth_plugin_data_len
  packet_read(hs, NULL, 10); // reserved, all 0s
  char *auth_plugin_data_2 = packet_read_fixed_string(hs, 13);
  char *scramble = get_scramble(auth_plugin_data_1, auth_plugin_data_2);
  free(auth_plugin_data_1);
  free(auth_plugin_data_2);

  const char *auth_plugin_name = packet_read_null_string(hs);
  if (strcmp(auth_plugin_name, "mysql_native_password") != 0) {
    // TODO: Err?
    free(ctx);
    return NULL;
  }

  t_packet *hs_res = handshake_response(conn, scramble);
  packet_send(hs_res, socket);
  packet_destroy(hs_res);

  ctx->capabilities = capabilities;
  ctx->socket = socket;
  ctx->protocol_version = protocol_version;
  ctx->server_version = server_version;

  packet_destroy(hs);
  return ctx;
}

void sql_query(SQL_Context ctx, char *query) {}

int main() {
  SQL_Connection connection = (SQL_Connection){.ip = "localhost",
                                               .port = "3306",
                                               .username = "tomi",
                                               .password = "12345",
                                               .db = "driver_test"};
  SQL_Context *ctx = sql_connect(connection);
  sql_query(*ctx, "SELECT * from prueba");

  return 0;
}
