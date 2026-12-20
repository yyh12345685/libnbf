#pragma once

#include <cstddef>
#include <cstdint>

namespace bdf {
namespace boost_context {

using fcontext_t = void*;
using context_function = void (*)(intptr_t);

extern "C" intptr_t jump_fcontext(
    fcontext_t* from, fcontext_t to, intptr_t value,
    bool preserve_fpu = false);
extern "C" fcontext_t make_fcontext(
    void* stack_top, std::size_t stack_size, context_function function);

}  // namespace boost_context
}  // namespace bdf
