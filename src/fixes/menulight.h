#pragma once

#include <cstddef>
#include <cstdint>

namespace contracts {

// True for the byte code of the post filter's last colour table pass (VA 0x776178), whatever comments it carries.
bool IsColourTableShader(const uint32_t* tokens, size_t count);

}  // namespace contracts
