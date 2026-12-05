#pragma once

// The names of a model as the cache keeps them. A name of the original files is bytes in an encoding that
// the knowledge center does not name, and the cache takes only UTF-8 without control characters. The Nexum
// keeps such a name without losing anything, by a rule of its own (the spec of slice 3, CA-07).

#include <string>
#include <string_view>

namespace muimport::convert {

// Gives the name with each byte outside printable ASCII (below 20, 7F and above) written as %XX, two
// hexadecimal digits in upper case, and each % of the name itself as %25. Every other byte stays as it is,
// so a name in printable ASCII without a % comes back unchanged, and every byte can be read back from the
// text. When the text differs from the name, the conversion warns about it.
[[nodiscard]] std::string EscapeName(std::string_view name);

} // namespace muimport::convert
