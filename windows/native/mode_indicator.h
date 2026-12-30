#pragma once
#include <ctffunc.h>
#include <ctfutb.h>
#include <olectl.h>
#include <atomic>
#include <functional>
#include <wrl/client.h>
#include "protocol.h"

namespace cangjie {
inline std::atomic<long> tip_objects = 0;
inline constexpr int kBrandIcon = 101;
inline constexpr int kChineseIcon = 102;
inline constexpr int kEnglishIcon = 103;

class ModeIndicator final : public ITfLangBarItemButton, public ITfSource {
 public:
  explicit ModeIndicator(HMODULE module, std::function<void()> on_click = {})
      : module_(module), on_click_(std::move(on_click)) {
    ++tip_objects;
  }
  ~ModeIndicator() { --tip_objects; }

  void update_mode(bool ascii, bool force = false) {
    const bool changed = (ascii_ != ascii) || hidden_;
    if (!changed && !force) return;
    ascii_ = ascii;
    hidden_ = false;
    notify(TF_LBI_STATUS | TF_LBI_ICON | TF_LBI_TEXT | TF_LBI_TOOLTIP);
  }
  void detach_callback() { on_click_ = {}; }

  STDMETHODIMP QueryInterface(REFIID iid, void** result) override {
    if (!result) return E_POINTER;
    *result = nullptr;
    if (iid == IID_IUnknown || iid == IID_ITfLangBarItem || iid == IID_ITfLangBarItemButton)
      *result = static_cast<ITfLangBarItemButton*>(this);
    else if (iid == IID_ITfSource)
      *result = static_cast<ITfSource*>(this);
    else
      return E_NOINTERFACE;
    AddRef();
    return S_OK;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return ++refs_; }
  STDMETHODIMP_(ULONG) Release() override {
    const auto count = --refs_;
    if (!count) delete this;
    return count;
  }
  STDMETHODIMP GetInfo(TF_LANGBARITEMINFO* info) override {
    if (!info) return E_POINTER;
    *info = {};
    info->clsidService = kService;
    info->guidItem = GUID_LBI_INPUTMODE;
    info->dwStyle = TF_LBI_STYLE_BTN_BUTTON | TF_LBI_STYLE_SHOWNINTRAY;
    info->ulSort = 1;
    wcscpy_s(info->szDescription, L"倉頡+ 中英模式");
    return S_OK;
  }
  STDMETHODIMP GetStatus(DWORD* status) override {
    if (!status) return E_POINTER;
    *status = hidden_ ? TF_LBI_STATUS_HIDDEN : 0;
    return S_OK;
  }
  STDMETHODIMP Show(BOOL show) override {
    hidden_ = !show;
    notify(TF_LBI_STATUS);
    return S_OK;
  }
  STDMETHODIMP GetTooltipString(BSTR* text) override {
    return get_string(text, ascii_ ? L"倉頡+ 英文模式（點擊切換中文）" : L"倉頡+ 中文模式（點擊切換英文）");
  }
  STDMETHODIMP OnClick(TfLBIClick click, POINT, const RECT*) override {
    if (click == TF_LBI_CLK_LEFT && on_click_) on_click_();
    return S_OK;
  }
  STDMETHODIMP InitMenu(ITfMenu*) override { return E_NOTIMPL; }
  STDMETHODIMP OnMenuSelect(UINT) override { return E_NOTIMPL; }
  STDMETHODIMP GetIcon(HICON* icon) override {
    if (!icon) return E_POINTER;
    const int cx = GetSystemMetrics(SM_CXSMICON);
    const int cy = GetSystemMetrics(SM_CYSMICON);
    *icon = static_cast<HICON>(LoadImageW(module_, MAKEINTRESOURCEW(
        ascii_ ? kEnglishIcon : kChineseIcon), IMAGE_ICON, cx > 0 ? cx : 16,
        cy > 0 ? cy : 16, 0));
    return *icon ? S_OK : HRESULT_FROM_WIN32(GetLastError());
  }
  STDMETHODIMP GetText(BSTR* text) override { return get_string(text, ascii_ ? L"A" : L"中"); }
  STDMETHODIMP AdviseSink(REFIID iid, IUnknown* sink, DWORD* cookie) override {
    if (!sink || !cookie) return E_POINTER;
    if (iid != IID_ITfLangBarItemSink) return CONNECT_E_CANNOTCONNECT;
    if (sink_) return CONNECT_E_ADVISELIMIT;
    const auto hr = sink->QueryInterface(IID_PPV_ARGS(&sink_));
    if (SUCCEEDED(hr)) *cookie = 1;
    return hr;
  }
  STDMETHODIMP UnadviseSink(DWORD cookie) override {
    if (!sink_ || cookie != 1) return CONNECT_E_NOCONNECTION;
    sink_.Reset();
    return S_OK;
  }
 private:
  static HRESULT get_string(BSTR* text, const wchar_t* value) {
    if (!text) return E_POINTER;
    *text = SysAllocString(value);
    return *text ? S_OK : E_OUTOFMEMORY;
  }
  void notify(DWORD change) {
    if (auto sink = sink_) sink->OnUpdate(change);
  }
  ULONG refs_ = 1;
  HMODULE module_;
  std::function<void()> on_click_;
  bool ascii_ = false;
  bool hidden_ = false;
  Microsoft::WRL::ComPtr<ITfLangBarItemSink> sink_;
};
}  // namespace cangjie
