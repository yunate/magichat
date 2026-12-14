#pragma once

#include <ddbase/ddsingleton.hpp>
#include <ddwin/ddnative_window.h>
#include <functional>
#include <unordered_map>

namespace magichat::nativeWorker {

class MessageWindow : public dd::ddnative_window {
public:
  using MessageHandler = std::function<LRESULT(WPARAM, LPARAM)>;

  static MessageWindow& get_instance() { return dd::ddsingleton<MessageWindow>::get_instance(); }
  MessageWindow(const MessageWindow&) = delete;
  MessageWindow& operator=(const MessageWindow&) = delete;

  DDWIN_PROC_CHAIN_DEFINE(MessageWindow, ddnative_window);
  bool init_window() override;
  bool win_proc(HWND window, UINT message, WPARAM word, LPARAM data, LRESULT& result);
  void close();
  void registerMessageHander(UINT message, MessageHandler handler);
  bool postMessage(UINT message, WPARAM word = 0, LPARAM data = 0) const;
  LRESULT sendMessage(UINT message, WPARAM word = 0, LPARAM data = 0) const;

private:
  friend class dd::ddsingleton_wrapper<MessageWindow>;
  MessageWindow() : ddnative_window(L"") {}

  std::unordered_map<UINT, MessageHandler> _handlers;
};

}