#pragma once
#include "../shell/shell.h"

namespace apps {
constexpr const char* kDiagnostics[shell::diagnosticCount] = {
    "Touch test", "Keyboard test", "Input test", "Cellular test"};
constexpr shell::Page kDiagnosticPages[shell::diagnosticCount] = {
    shell::Page::touchTest, shell::Page::keyboardTest, shell::Page::input, shell::Page::cellular};
inline void openDiagnostic(shell::State& state, size_t row) {
  state.diagnosticSelection = row;
  state.page = kDiagnosticPages[row];
}
}
