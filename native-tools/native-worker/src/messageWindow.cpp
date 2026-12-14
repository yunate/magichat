#include "messageWindow.h"
#include <ddbase/windows/ddmoudle_utils.h>
#include <stdexcept>
#include <utility>

namespace magichat::nativeWorker {

bool MessageWindow::init_window() {
  if (m_hWnd) return true;
  if (!register_window_class()) return false;
  m_hWnd = CreateWindowExW(0, get_class_name(), m_title.c_str(), 0, 0, 0, 0, 0,
    HWND_MESSAGE, nullptr, dd::ddmoudle_utils::get_moudleW(), this);
  return m_hWnd != nullptr;
}

bool MessageWindow::win_proc(HWND, UINT message, WPARAM word, LPARAM data, LRESULT& result) {
  if (message == WM_NCDESTROY) {
    m_hWnd = nullptr;
    _handlers.clear();
    return false;
  }
  const auto handler = _handlers.find(message);
  if (handler == _handlers.end()) return false;
  result = handler->second(word, data);
  return true;
}

void MessageWindow::close() {
  if (m_hWnd) DestroyWindow(m_hWnd);
}

void MessageWindow::registerMessageHander(UINT message, MessageHandler handler) {
  if (!handler || message < WM_APP || message > 0xbfff) throw std::invalid_argument("Invalid application message handler.");
  if (!_handlers.emplace(message, std::move(handler)).second) throw std::logic_error("Message handler already registered.");
}

bool MessageWindow::postMessage(UINT message, WPARAM word, LPARAM data) const {
  return m_hWnd && PostMessageW(m_hWnd, message, word, data) != FALSE;
}

LRESULT MessageWindow::sendMessage(UINT message, WPARAM word, LPARAM data) const {
  return SendMessageW(m_hWnd, message, word, data);
}

}