#ifndef PROTOCOL__H
#define PROTOCOL__H

// Opcodes for client-server communication
typedef enum {
  CONNECT = 1,
  DISCONNECT = 2,
  DEFINE = 3,
  RESERVE = 4,
  EXE = 5,
  LIST = 6,
  NOOP = 7
} Opcode;

#endif