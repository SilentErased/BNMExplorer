#pragma once

#include <stdint.h>
#include "common_header.h"

typedef enum { kFunctionInlineHook, kInstructionInstrument } InterceptEntryType;

class InterceptRouting;

typedef struct InterceptEntry {
  uint32_t id;
  InterceptEntryType type;
  InterceptRouting *routing;

  union {
    addr_t addr;
    addr_t patched_addr;
  };
  uint32_t patched_size = 0;

  addr_t relocated_addr = 0;
  uint32_t relocated_size = 0;

  uint8_t origin_insns[256] = {};
  uint32_t origin_insn_size = 0;

  bool thumb_mode = false;

  InterceptEntry(InterceptEntryType type, addr_t address);
} InterceptEntry;