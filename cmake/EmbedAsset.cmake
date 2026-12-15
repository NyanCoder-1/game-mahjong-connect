file(READ "${INPUT}" hex_content HEX)

if(hex_content STREQUAL "")
    set(c_bytes "  0x00")
else()
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1, " c_bytes "${hex_content}")
    string(APPEND c_bytes "0x00")
endif()

string(TOUPPER "${VAR_NAME}" guard_upper)
string(REGEX REPLACE "[^A-Z0-9_]" "_" guard_upper "${guard_upper}")
set(include_guard "EMBEDDED_${guard_upper}_H_")

set(header_text
"#ifndef ${include_guard}
#define ${include_guard}

#include <stddef.h>

static const unsigned char ${VAR_NAME}[] = {
  ${c_bytes}
};
static const size_t ${VAR_NAME}_len = sizeof(${VAR_NAME}) - 1;

#endif /* ${include_guard} */
")

file(WRITE "${OUTPUT}" "${header_text}")