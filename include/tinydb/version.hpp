#pragma once  // Impede que o mesmo header seja incluído mais de uma vez durante a compilação.

namespace tinydb {
inline constexpr const char *VERSION = "0.1.0"; // inline constexpr - permite que essa constante seja definida no header sem causar problemas de múltiplas definições.
}
