#include "packet.h"
#include "buffer.h"
#include <stdio.h>

t_packet *packet_create() {
  t_packet *packet = malloc(sizeof(t_packet));
  if (packet == NULL)
    return NULL;

  packet->buffer = buffer_create();
  return packet;
}

void packet_destroy(t_packet *packet) {
  buffer_destroy(packet->buffer);
  free(packet);
}

int packet_add(t_packet *packet, void *data, size_t size) {
  return buffer_add(packet->buffer, data, size);
}

void packet_read(t_packet *packet, void *data, size_t size) {
  buffer_read(packet->buffer, data, size);
}

int packet_add_uint32(t_packet *packet, uint32_t data) {
  return buffer_add_uint32(packet->buffer, data);
}

int packet_add_uint16(t_packet *packet, uint16_t data) {
  return buffer_add_uint16(packet->buffer, data);
}

int packet_add_uint8(t_packet *packet, uint8_t data) {
  return buffer_add_uint8(packet->buffer, data);
}

int packet_add_null_string(t_packet *packet, char *string) {
  uint32_t length = strlen(string);
  int err_string = buffer_add_string(packet->buffer, length, string);
  int err = buffer_add_uint8(packet->buffer, '\0');
  if ((err && err_string) == 0)
    return 0;
  else
    return -1;
}

int packet_add_string(t_packet *packet, char *string) {
  uint32_t length = strlen(string);
  int err = buffer_add_uint32(packet->buffer, length);
  int err_string = buffer_add_string(packet->buffer, length, string);
  if ((err && err_string) == 0)
    return 0;
  else
    return -1;
}

uint32_t packet_read_uint32(t_packet *packet) {
  return buffer_read_uint32(packet->buffer);
}

uint16_t packet_read_uint16(t_packet *packet) {
  return buffer_read_uint16(packet->buffer);
}

uint8_t packet_read_uint8(t_packet *packet) {
  return buffer_read_uint8(packet->buffer);
}

char *packet_read_string(t_packet *packet) {
  uint32_t length = buffer_read_uint32(packet->buffer);
  return buffer_read_string(packet->buffer, length);
}

char *packet_read_fixed_string(t_packet *packet, uint32_t length) {
  return buffer_read_string(packet->buffer, length);
}

char *packet_read_null_string(t_packet *packet) {
  t_buffer *buffer = buffer_create();

  uint8_t byte = packet_read_uint8(packet);
  while (byte != '\0') {
    buffer_add_uint8(buffer, byte);
    byte = packet_read_uint8(packet);
  }
  buffer_add_uint8(buffer, byte);
  return buffer->stream;
}

int packet_send(t_packet *packet, int socket) {
  t_buffer *send_buffer = buffer_create();
  if (send_buffer == NULL)
    return -1;

  int err_stream =
      buffer_add(send_buffer, packet->buffer->stream, packet->buffer->size);
  if (err_stream == -1)
    return -1;

  int err_send = send(socket, send_buffer->stream, send_buffer->size, 0);
  if (err_send == -1)
    return -1;

  buffer_destroy(send_buffer);
  return 0;
}

t_packet *packet_recieve(int socket) {
  t_packet *packet = packet_create();
  if (packet == NULL)
    return NULL;

  uint8_t size_1 = 0;
  uint8_t size_2 = 0;
  uint8_t size_3 = 0;

  if (recv(socket, &size_1, sizeof(uint8_t), MSG_WAITALL) == 0)
    return NULL;
  if (recv(socket, &size_2, sizeof(uint8_t), MSG_WAITALL) == 0)
    return NULL;
  if (recv(socket, &size_3, sizeof(uint8_t), MSG_WAITALL) == 0)
    return NULL;

  packet->buffer->size = size_1 + (size_2 << 8) + (size_3 << 16);
  uint8_t sequence_id = 0;

  if (recv(socket, &sequence_id, sizeof(uint8_t), MSG_WAITALL) == 0)
    return NULL;

  if (packet->buffer->size > 0) {
    packet->buffer->stream = malloc(packet->buffer->size);
    if (packet->buffer->stream == NULL)
      return NULL;

    int err_stream =
        recv(socket, packet->buffer->stream, packet->buffer->size, MSG_WAITALL);
    if (err_stream == 0)
      return NULL;
  }

  return packet;
}

t_packet *packet_dup(t_packet *packet) {
  t_packet *duplicated = packet_create();
  if (duplicated == NULL)
    return NULL;

  duplicated->buffer = buffer_dup(packet->buffer);

  if (duplicated->buffer == NULL) {
    packet_destroy(duplicated);
    return NULL;
  }
  return duplicated;
};

void dump_packet(t_packet *packet) {
  for (u_int32_t i = 0; i < packet->buffer->size; i++) {
    printf("0x%02X\n", packet_read_uint8(packet));
  }
}
