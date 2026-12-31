#include "mode_indicator.h"
#include <msctf.h>
#include <commctrl.h>
#include <d2d1.h>
#include <dwrite.h>
#include <dwmapi.h>
#include <wrl/client.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <new>
#include <utility>

using Microsoft::WRL::ComPtr;
using namespace cangjie;
namespace {
HMODULE module = nullptr;

// 5 refined dark palettes (candidate characters stay uniform crisp white)
constexpr UINT_PTR kEchoHideTimerId = 1;
constexpr UINT kEchoHideMs = 4000;

struct Palette {
  COLORREF hilite_bg;
  COLORREF accent_bar;
  COLORREF num_normal;
  COLORREF num_hilite;
  COLORREF text_normal;
  COLORREF text_hilite;
  COLORREF comment_normal;
  COLORREF comment_hilite;
};

constexpr COLORREF kBgColor = RGB(34, 34, 34);
constexpr COLORREF kBorderColor = RGB(62, 62, 62);
constexpr COLORREF kHoverBgColor = RGB(44, 46, 56);
constexpr COLORREF kHintMutedColor = RGB(160, 164, 174);

constexpr Palette kPalettes[5] = {
    // 0: 靛灰杏橘 (Scheme E - Default)
    {RGB(52, 56, 76), RGB(139, 153, 230), RGB(184, 184, 184), RGB(196, 204, 245),
     RGB(240, 240, 240), RGB(255, 255, 255), RGB(212, 157, 114), RGB(240, 196, 158)},
    // 1: 琥珀天藍 (Scheme A)
    {RGB(62, 53, 38), RGB(226, 171, 61), RGB(184, 184, 184), RGB(240, 212, 148),
     RGB(240, 240, 240), RGB(255, 255, 255), RGB(127, 179, 222), RGB(178, 214, 245)},
    // 2: 琥珀鼠尾草 (Scheme B)
    {RGB(61, 53, 39), RGB(223, 168, 62), RGB(184, 184, 184), RGB(237, 211, 154),
     RGB(240, 240, 240), RGB(255, 255, 255), RGB(130, 191, 155), RGB(178, 224, 196)},
    // 3: 海軍陶土橘 (Scheme C)
    {RGB(37, 70, 102), RGB(92, 159, 224), RGB(184, 184, 184), RGB(168, 209, 245),
     RGB(240, 240, 240), RGB(255, 255, 255), RGB(219, 143, 110), RGB(245, 190, 159)},
    // 4: 松石香檳金 (Scheme D)
    {RGB(34, 69, 74), RGB(84, 169, 173), RGB(184, 184, 184), RGB(163, 219, 222),
     RGB(240, 240, 240), RGB(255, 255, 255), RGB(207, 176, 122), RGB(235, 210, 164)},
};

const Palette& palette_for(uint32_t id) {
  return kPalettes[id < ARRAYSIZE(kPalettes) ? id : 0];
}

D2D1_COLOR_F to_d2d_color(COLORREF c) {
  return D2D1::ColorF(GetRValue(c) / 255.0f, GetGValue(c) / 255.0f, GetBValue(c) / 255.0f, 1.0f);
}

int scale_dpi(int value, UINT dpi) {
  return MulDiv(value, static_cast<int>(dpi ? dpi : 96), 96);
}

int key_symbol(WPARAM virtual_key, LPARAM flags, bool released, int& mask) {
  BYTE keys[256]{};
  if (!GetKeyboardState(keys)) return 0;
  if (keys[VK_SHIFT] & 0x80) mask |= kShift;
  if (keys[VK_CONTROL] & 0x80) mask |= kControl;
  if (keys[VK_MENU] & 0x80) mask |= kAlt;
  if (keys[VK_CAPITAL] & 1) mask |= kLock;
  if (released) mask |= kRelease;
  if (keys[VK_LWIN] & 0x80 || keys[VK_RWIN] & 0x80) return 0;
  const UINT scan = (static_cast<UINT>(flags) >> 16) & 0xff;
  switch (virtual_key) {
    case VK_SHIFT: return scan == 0x36 ? 0xffe2 : 0xffe1;
    case VK_CAPITAL:
      if (!released) mask ^= kLock;
      return 0xffe5;
    case VK_BACK: return 0xff08;
    case VK_TAB: return 0xff09;
    case VK_RETURN: return (flags & (1 << 24)) ? 0xff8d : 0xff0d;
    case VK_ESCAPE: return 0xff1b;
    case VK_LEFT: return 0xff51;
    case VK_UP: return 0xff52;
    case VK_RIGHT: return 0xff53;
    case VK_DOWN: return 0xff54;
    case VK_PRIOR: return 0xff55;
    case VK_NEXT: return 0xff56;
    case VK_SPACE: return ' ';
    case VK_F4: return 0xffc1;
    case VK_NUMPAD0: return 0xffb0;
    case VK_NUMPAD1: return 0xffb1;
    case VK_NUMPAD2: return 0xffb2;
    case VK_NUMPAD3: return 0xffb3;
    case VK_NUMPAD4: return 0xffb4;
    case VK_NUMPAD5: return 0xffb5;
    case VK_NUMPAD6: return 0xffb6;
    case VK_NUMPAD7: return 0xffb7;
    case VK_NUMPAD8: return 0xffb8;
    case VK_NUMPAD9: return 0xffb9;
  }
  if (mask & (kControl | kAlt)) return 0;
  wchar_t converted[4]{};
  constexpr UINT keep_keyboard_state = 4;
  const int count = ToUnicodeEx(static_cast<UINT>(virtual_key), scan, keys,
                                converted, ARRAYSIZE(converted),
                                keep_keyboard_state, GetKeyboardLayout(0));
  return count == 1 && converted[0] >= 0x20 && converted[0] < 0x7f ? converted[0] : 0;
}

class TextService;

struct CandidateViewState {
  TextService* owner = nullptr;
  uint32_t count = 0;
  int32_t highlighted = -1;
  int32_t hovered = -1;
  uint32_t theme_id = 0;
  bool tracking_mouse = false;
  bool win11_rounded = false;
  UINT dpi = 96;
  // Layout metrics in DIPs (96 DPI) for Direct2D/DirectWrite
  float label_col_dip = 0.0f;
  float text_col_dip = 0.0f;
  float row_h_dip = 0.0f;
  float outer_pad_dip = 8.0f;
  float row_pad_x_dip = 10.0f;
  float row_pad_y_dip = 4.0f;
  float label_gap_dip = 7.0f;
  float col_gap_dip = 12.0f;
  float row_gap_dip = 2.0f;
  D2D1_RECT_F row_dips[kMaxCandidates]{};
  // Layout metrics in physical pixels (for mouse hit-testing & GDI fallback)
  int label_col_w = 0;
  int text_col_w = 0;
  int row_h = 0;
  int outer_pad = 0;
  int row_pad_x = 0;
  int row_pad_y = 0;
  int col_gap = 0;
  CandidateItem items[kMaxCandidates]{};
  RECT row_rects[kMaxCandidates]{};
  // Direct2D / DirectWrite resources
  ComPtr<ID2D1Factory> d2d_factory;
  ComPtr<IDWriteFactory> dwrite_factory;
  ComPtr<IDWriteTextFormat> text_format;
  ComPtr<ID2D1HwndRenderTarget> render_target;

  void release_d2d_target() { render_target.Reset(); }
  void release_all_d2d() {
    render_target.Reset();
    text_format.Reset();
    dwrite_factory.Reset();
    d2d_factory.Reset();
  }
};

class Edit final : public ITfEditSession {
 public:
  Edit(TextService* owner, ITfContext* context, const Response& reply, uint64_t epoch);
  ~Edit();
  STDMETHODIMP QueryInterface(REFIID iid, void** result) override;
  STDMETHODIMP_(ULONG) AddRef() override { return ++refs_; }
  STDMETHODIMP_(ULONG) Release() override {
    const auto count = --refs_;
    if (!count) delete this;
    return count;
  }
  STDMETHODIMP DoEditSession(TfEditCookie cookie) override;
 private:
  ULONG refs_ = 1;
  TextService* owner_;
  ComPtr<ITfContext> context_;
  Response reply_;
  uint64_t epoch_;
};

class Cancel final : public ITfEditSession {
 public:
  explicit Cancel(ITfComposition* composition) : composition_(composition) { ++tip_objects; }
  ~Cancel() { --tip_objects; }
  STDMETHODIMP QueryInterface(REFIID iid, void** result) override {
    if (!result) return E_POINTER;
    *result = nullptr;
    if (iid != IID_IUnknown && iid != IID_ITfEditSession) return E_NOINTERFACE;
    *result = static_cast<ITfEditSession*>(this);
    AddRef();
    return S_OK;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return ++refs_; }
  STDMETHODIMP_(ULONG) Release() override {
    const auto count = --refs_;
    if (!count) delete this;
    return count;
  }
  STDMETHODIMP DoEditSession(TfEditCookie cookie) override {
    ComPtr<ITfRange> range;
    if (SUCCEEDED(composition_->GetRange(&range))) range->SetText(cookie, 0, L"", 0);
    return composition_->EndComposition(cookie);
  }
 private:
  ULONG refs_ = 1;
  ComPtr<ITfComposition> composition_;
};

LRESULT CALLBACK paint_candidates(HWND window, UINT message, WPARAM wparam, LPARAM lparam,
                                   UINT_PTR id, DWORD_PTR data);

class CompartmentSink final : public ITfCompartmentEventSink {
 public:
  explicit CompartmentSink(std::function<void()> on_change)
      : on_change_(std::move(on_change)) {
    ++tip_objects;
  }
  ~CompartmentSink() { --tip_objects; }
  void detach() { on_change_ = {}; }
  STDMETHODIMP QueryInterface(REFIID iid, void** result) override {
    if (!result) return E_POINTER;
    *result = nullptr;
    if (iid == IID_IUnknown || iid == IID_ITfCompartmentEventSink) {
      *result = static_cast<ITfCompartmentEventSink*>(this);
      AddRef();
      return S_OK;
    }
    return E_NOINTERFACE;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return ++refs_; }
  STDMETHODIMP_(ULONG) Release() override {
    const auto count = --refs_;
    if (!count) delete this;
    return count;
  }
  STDMETHODIMP OnChange(REFGUID) override {
    if (on_change_) on_change_();
    return S_OK;
  }
 private:
  ULONG refs_ = 1;
  std::function<void()> on_change_;
};

class TextService final : public ITfTextInputProcessorEx,
                          public ITfKeyEventSink,
                          public ITfCompositionSink,
                          public ITfThreadFocusSink {
 public:
  TextService() { ++tip_objects; }
  ~TextService() {
    if (indicator_) indicator_->detach_callback();
    if (openclose_sink_) openclose_sink_->detach();
    if (panel_) DestroyWindow(panel_);
    if (candidate_font_) DeleteObject(candidate_font_);
    --tip_objects;
  }
  STDMETHODIMP QueryInterface(REFIID iid, void** result) override {
    if (!result) return E_POINTER;
    *result = nullptr;
    if (iid == IID_IUnknown || iid == IID_ITfTextInputProcessor)
      *result = static_cast<ITfTextInputProcessor*>(this);
    else if (iid == IID_ITfTextInputProcessorEx)
      *result = static_cast<ITfTextInputProcessorEx*>(this);
    else if (iid == IID_ITfKeyEventSink)
      *result = static_cast<ITfKeyEventSink*>(this);
    else if (iid == IID_ITfCompositionSink)
      *result = static_cast<ITfCompositionSink*>(this);
    else if (iid == IID_ITfThreadFocusSink)
      *result = static_cast<ITfThreadFocusSink*>(this);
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

  STDMETHODIMP Activate(ITfThreadMgr* manager, TfClientId client) override {
    return ActivateEx(manager, client, 0);
  }
  STDMETHODIMP ActivateEx(ITfThreadMgr* manager, TfClientId client, DWORD flags) override {
    if (!manager) return E_INVALIDARG;
    thread_mgr_ = manager;
    client_ = client;
    disabled_ = !!(flags & TF_TMAE_SECUREMODE);
    try {
      pipe_ = pipe_name();
    } catch (...) {
      thread_mgr_.Reset();
      return E_OUTOFMEMORY;
    }
    const auto hr = manager->QueryInterface(IID_PPV_ARGS(&keystrokes_));
    if (FAILED(hr)) {
      thread_mgr_.Reset();
      return hr;
    }
    const auto listen = keystrokes_->AdviseKeyEventSink(client_, this, TRUE);
    if (FAILED(listen)) {
      keystrokes_.Reset();
      thread_mgr_.Reset();
      return listen;
    }
    if (!disabled_) {
      if (SUCCEEDED(manager->QueryInterface(IID_PPV_ARGS(&bar_)))) {
        indicator_.Attach(new (std::nothrow) ModeIndicator(module, [this]() { toggle_ascii_mode(); }));
        if (indicator_) {
          if (SUCCEEDED(bar_->AddItem(indicator_.Get()))) {
            indicator_->Show(TRUE);
          } else {
            indicator_.Reset();
          }
        }
      }
      set_keyboard_open(true);
      sync_input_mode_compartment(ascii_mode_);
      advise_openclose_compartment();
      ComPtr<ITfSource> source;
      if (SUCCEEDED(manager->QueryInterface(IID_PPV_ARGS(&source)))) {
        source->AdviseSink(IID_ITfThreadFocusSink,
                           static_cast<ITfThreadFocusSink*>(this), &focus_cookie_);
      }
    }
    return S_OK;
  }
  STDMETHODIMP Deactivate() override {
    unadvise_openclose_compartment();
    if (thread_mgr_ && focus_cookie_ != TF_INVALID_COOKIE) {
      ComPtr<ITfSource> source;
      if (SUCCEEDED(thread_mgr_->QueryInterface(IID_PPV_ARGS(&source))))
        source->UnadviseSink(focus_cookie_);
      focus_cookie_ = TF_INVALID_COOKIE;
    }
    if (indicator_) indicator_->detach_callback();
    if (bar_ && indicator_) bar_->RemoveItem(indicator_.Get());
    indicator_.Reset();
    bar_.Reset();
    reset_context();
    if (session_) {
      Response ignored;
      exchange(pipe_, {kProtocol, Operation::Close, session_}, ignored);
      session_ = 0;
    }
    if (keystrokes_) {
      keystrokes_->UnadviseKeyEventSink(client_);
      keystrokes_.Reset();
    }
    if (panel_) DestroyWindow(std::exchange(panel_, nullptr));
    view_.release_all_d2d();
    thread_mgr_.Reset();
    return S_OK;
  }

  STDMETHODIMP OnSetThreadFocus() override {
    if (!disabled_) {
      set_keyboard_open(true);
      sync_input_mode_compartment(ascii_mode_);
      if (indicator_) {
        indicator_->Show(TRUE);
        indicator_->update_mode(ascii_mode_, true);
      }
    }
    return S_OK;
  }
  STDMETHODIMP OnKillThreadFocus() override {
    reset_context();
    return S_OK;
  }

  STDMETHODIMP OnSetFocus(BOOL focused) override {
    if (!focused) reset_context();
    return S_OK;
  }
  STDMETHODIMP OnTestKeyDown(ITfContext* context, WPARAM key, LPARAM flags,
                             BOOL* eaten) override {
    return key_event(context, key, flags, false, true, eaten);
  }
  STDMETHODIMP OnKeyDown(ITfContext* context, WPARAM key, LPARAM flags,
                         BOOL* eaten) override {
    return key_event(context, key, flags, false, false, eaten);
  }
  STDMETHODIMP OnTestKeyUp(ITfContext* context, WPARAM key, LPARAM flags,
                           BOOL* eaten) override {
    return key_event(context, key, flags, true, true, eaten);
  }
  STDMETHODIMP OnKeyUp(ITfContext* context, WPARAM key, LPARAM flags,
                       BOOL* eaten) override {
    return key_event(context, key, flags, true, false, eaten);
  }
  STDMETHODIMP OnPreservedKey(ITfContext*, REFGUID, BOOL* eaten) override {
    if (!eaten) return E_POINTER;
    *eaten = FALSE;
    return S_OK;
  }
  STDMETHODIMP OnCompositionTerminated(TfEditCookie, ITfComposition* composition) override {
    if (composition_.Get() == composition) {
      composition_.Reset();
      reset_context();
    }
    return S_OK;
  }

  void select_candidate_by_click(int index) {
    if (index < 0 || index >= kMaxCandidates || !context_ || !has_session()) return;
    Response reply;
    if (!exchange(pipe_, {kProtocol, Operation::Select, session_, index, 0}, reply)) {
      session_ = 0;
      reset_context();
      return;
    }
    apply_ascii_mode(!!reply.ascii_mode);
    if (auto* edit = new (std::nothrow) Edit(this, context_.Get(), reply, epoch_)) {
      HRESULT edit_status = E_FAIL;
      const auto request_status = context_->RequestEditSession(
          client_, edit, TF_ES_ASYNCDONTCARE | TF_ES_READWRITE, &edit_status);
      edit->Release();
      if (FAILED(request_status) || FAILED(edit_status)) reset_context();
    }
  }

  void dismiss_root_echo() {
    if (panel_) {
      KillTimer(panel_, kEchoHideTimerId);
      ShowWindow(panel_, SW_HIDE);
    }
    if (!composition_ && session_) {
      Response ignored;
      if (!exchange(pipe_, {kProtocol, Operation::Clear, session_}, ignored))
        session_ = 0;
    }
  }

  void toggle_ascii_mode() {
    if (disabled_ || !has_session()) return;
    Response reply;
    if (!exchange(pipe_, {kProtocol, Operation::ToggleAscii, session_, 0, 0}, reply)) {
      session_ = 0;
      reset_context();
      return;
    }
    apply_ascii_mode(!!reply.ascii_mode, true);
    if (panel_) ShowWindow(panel_, SW_HIDE);
    if (context_ && composition_) {
      if (auto* edit = new (std::nothrow) Edit(this, context_.Get(), reply, epoch_)) {
        HRESULT edit_status = E_FAIL;
        context_->RequestEditSession(client_, edit, TF_ES_ASYNC | TF_ES_READWRITE, &edit_status);
        edit->Release();
      }
    }
  }

  HRESULT apply(ITfContext* context, TfEditCookie cookie, const Response& reply,
                uint64_t epoch) {
    if (context_.Get() != context || epoch_ != epoch) return S_OK;
    if (reply.commit[0]) {
      const HRESULT hr = insert_commit(context, cookie, reply.commit);
      if (FAILED(hr)) {
        reset_context();
        return hr;
      }
    }
    if (reply.composing && reply.preview[0]) {
      if (!composition_) start_composition(context, cookie);
      ComPtr<ITfRange> range;
      if (composition_ && SUCCEEDED(composition_->GetRange(&range)) &&
          SUCCEEDED(range->SetText(cookie, 0, reply.preview,
                                   static_cast<LONG>(wcslen(reply.preview))))) {
        place_caret(context, cookie, range.Get());
      }
    } else if (composition_) {
      auto ended = std::move(composition_);
      ComPtr<ITfRange> range;
      if (SUCCEEDED(ended->GetRange(&range))) range->SetText(cookie, 0, L"", 0);
      ended->EndComposition(cookie);
    }
    show_candidates(context, cookie, reply);
    return S_OK;
  }

 private:
  ULONG refs_ = 1;
  TfClientId client_ = TF_CLIENTID_NULL;
  ComPtr<ITfThreadMgr> thread_mgr_;
  ComPtr<ITfKeystrokeMgr> keystrokes_;
  ComPtr<ITfLangBarItemMgr> bar_;
  ComPtr<ModeIndicator> indicator_;
  ComPtr<ITfCompartment> openclose_comp_;
  ComPtr<CompartmentSink> openclose_sink_;
  DWORD openclose_cookie_ = TF_INVALID_COOKIE;
  DWORD focus_cookie_ = TF_INVALID_COOKIE;
  ComPtr<ITfContext> context_;
  ComPtr<ITfComposition> composition_;
  std::wstring pipe_;
  uint64_t session_ = 0;
  uint64_t epoch_ = 0;
  ULONGLONG last_launch_tick_ = 0;
  bool disabled_ = false;
  bool ascii_mode_ = false;
  bool updating_compartment_ = false;
  HWND panel_ = nullptr;
  HFONT candidate_font_ = nullptr;
  UINT candidate_dpi_ = 0;
  std::wstring ui_font_face_ = L"Microsoft JhengHei UI";
  uint32_t ui_font_size_ = 15;
  uint32_t ui_font_weight_ = 700;
  CandidateViewState view_{};
  bool test_key_down_pending_ = false;
  bool test_key_up_pending_ = false;

  bool is_keyboard_open() {
    if (!thread_mgr_) return true;
    ComPtr<ITfCompartmentMgr> mgr;
    ComPtr<ITfCompartment> comp;
    if (FAILED(thread_mgr_->QueryInterface(IID_PPV_ARGS(&mgr))) ||
        FAILED(mgr->GetCompartment(GUID_COMPARTMENT_KEYBOARD_OPENCLOSE, &comp)))
      return true;
    VARIANT var{};
    VariantInit(&var);
    bool open = false;
    if (SUCCEEDED(comp->GetValue(&var)) && var.vt == VT_I4) open = (var.lVal != 0);
    VariantClear(&var);
    return open;
  }

  void set_keyboard_open(bool open) {
    if (!thread_mgr_) return;
    ComPtr<ITfCompartmentMgr> mgr;
    ComPtr<ITfCompartment> comp;
    if (FAILED(thread_mgr_->QueryInterface(IID_PPV_ARGS(&mgr))) ||
        FAILED(mgr->GetCompartment(GUID_COMPARTMENT_KEYBOARD_OPENCLOSE, &comp)))
      return;
    VARIANT var{};
    var.vt = VT_I4;
    var.lVal = open ? 1 : 0;
    updating_compartment_ = true;
    comp->SetValue(client_, &var);
    updating_compartment_ = false;
  }

  void sync_input_mode_compartment(bool ascii) {
    if (!thread_mgr_) return;
    ComPtr<ITfCompartmentMgr> mgr;
    ComPtr<ITfCompartment> comp;
    if (FAILED(thread_mgr_->QueryInterface(IID_PPV_ARGS(&mgr))) ||
        FAILED(mgr->GetCompartment(GUID_COMPARTMENT_KEYBOARD_INPUTMODE_CONVERSION, &comp)))
      return;
    DWORD flags = 0;
    VARIANT var{};
    VariantInit(&var);
    if (SUCCEEDED(comp->GetValue(&var)) && var.vt == VT_I4)
      flags = static_cast<DWORD>(var.lVal);
    VariantClear(&var);
    if (ascii)
      flags &= ~static_cast<DWORD>(TF_CONVERSIONMODE_NATIVE);
    else
      flags |= TF_CONVERSIONMODE_NATIVE;
    var.vt = VT_I4;
    var.lVal = static_cast<LONG>(flags);
    comp->SetValue(client_, &var);
  }

  void advise_openclose_compartment() {
    if (!thread_mgr_) return;
    ComPtr<ITfCompartmentMgr> mgr;
    if (FAILED(thread_mgr_->QueryInterface(IID_PPV_ARGS(&mgr))) ||
        FAILED(mgr->GetCompartment(GUID_COMPARTMENT_KEYBOARD_OPENCLOSE, &openclose_comp_)))
      return;
    openclose_sink_.Attach(new (std::nothrow) CompartmentSink([this]() {
      if (updating_compartment_ || disabled_) return;
      if (!is_keyboard_open()) {
        set_keyboard_open(true);
        if (indicator_) {
          indicator_->Show(TRUE);
          indicator_->update_mode(ascii_mode_, true);
        }
      }
    }));
    ComPtr<ITfSource> source;
    if (openclose_sink_ && SUCCEEDED(openclose_comp_->QueryInterface(IID_PPV_ARGS(&source)))) {
      if (FAILED(source->AdviseSink(IID_ITfCompartmentEventSink, openclose_sink_.Get(),
                                    &openclose_cookie_))) {
        openclose_cookie_ = TF_INVALID_COOKIE;
      }
    }
  }

  void unadvise_openclose_compartment() {
    if (openclose_sink_) openclose_sink_->detach();
    if (openclose_comp_ && openclose_cookie_ != TF_INVALID_COOKIE) {
      ComPtr<ITfSource> source;
      if (SUCCEEDED(openclose_comp_->QueryInterface(IID_PPV_ARGS(&source))))
        source->UnadviseSink(openclose_cookie_);
      openclose_cookie_ = TF_INVALID_COOKIE;
    }
    openclose_sink_.Reset();
    openclose_comp_.Reset();
  }

  void apply_ascii_mode(bool ascii, bool force_notify = false) {
    ascii_mode_ = ascii;
    set_keyboard_open(true);
    sync_input_mode_compartment(ascii);
    if (indicator_) indicator_->update_mode(ascii, force_notify);
  }

  void try_autostart_engine() {
    const ULONGLONG now = GetTickCount64();
    if (last_launch_tick_ && (now - last_launch_tick_) < 3000) return;
    last_launch_tick_ = now;
    try {
      const auto dir = std::filesystem::path(module_path(module)).parent_path();
      const auto exe = (dir / L"CangjiePlusEngine.exe").wstring();
      if (!std::filesystem::is_regular_file(exe)) return;
      STARTUPINFOW si{sizeof(si)};
      si.dwFlags = STARTF_USESHOWWINDOW;
      si.wShowWindow = SW_HIDE;
      PROCESS_INFORMATION pi{};
      if (CreateProcessW(exe.c_str(), nullptr, nullptr, nullptr, FALSE,
                         CREATE_NO_WINDOW | DETACHED_PROCESS, nullptr,
                         dir.c_str(), &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
      }
    } catch (...) {
    }
  }

  bool has_session() {
    if (session_) return true;
    Response opened;
    if (!exchange(pipe_, {kProtocol, Operation::Open}, opened)) {
      if (GetLastError() == ERROR_FILE_NOT_FOUND) {
        try_autostart_engine();
        for (int i = 0; i < 6; ++i) {
          Sleep(50);
          if (exchange(pipe_, {kProtocol, Operation::Open}, opened, 100)) break;
        }
      }
      if (!opened.ok) return false;
    }
    session_ = opened.session;
    apply_ascii_mode(!!opened.ascii_mode);
    return session_ != 0;
  }

  void reset_context() {
    ++epoch_;
    test_key_down_pending_ = false;
    test_key_up_pending_ = false;
    if (panel_) {
      KillTimer(panel_, kEchoHideTimerId);
      ShowWindow(panel_, SW_HIDE);
    }
    auto context = std::move(context_);
    auto composition = std::move(composition_);
    if (context && composition) {
      if (auto* cancel = new (std::nothrow) Cancel(composition.Get())) {
        HRESULT edit = E_FAIL;
        context->RequestEditSession(client_, cancel, TF_ES_ASYNC | TF_ES_READWRITE, &edit);
        cancel->Release();
      }
    }
    if (session_) {
      Response ignored;
      if (!exchange(pipe_, {kProtocol, Operation::Clear, session_}, ignored))
        session_ = 0;
    }
  }

  HRESULT key_event(ITfContext* context, WPARAM key, LPARAM flags, bool released,
                    bool test, BOOL* eaten) {
    if (!eaten) return E_POINTER;
    *eaten = FALSE;
    if (!context || disabled_) return S_OK;
    if (context_.Get() != context) {
      reset_context();
      context_ = context;
    }
    TF_STATUS status{};
    if (FAILED(context->GetStatus(&status)) ||
        (status.dwDynamicFlags & TF_SD_READONLY))
      return S_OK;

    // Match WeaselTSF's OnTestKeyDown/OnKeyDown deduplication without comparing lParam/flags,
    // because Qt / IMM32-bridged apps (such as LINE PC) can pass different flags between
    // OnTestKeyDown and OnKeyDown for the same physical keystroke.
    if (!released) {
      test_key_up_pending_ = false;
      if (test_key_down_pending_) {
        if (!test) test_key_down_pending_ = false;
        *eaten = TRUE;
        return S_OK;
      }
    } else {
      test_key_down_pending_ = false;
      if (test_key_up_pending_) {
        if (!test) test_key_up_pending_ = false;
        *eaten = TRUE;
        return S_OK;
      }
    }
    int mask = 0;
    const int translated = key_symbol(key, flags, released, mask);
    if (!translated || !has_session()) return S_OK;
    Response reply;
    if (!exchange(pipe_, {kProtocol, Operation::Key, session_, translated, mask},
                  reply)) {
      session_ = 0;
      reset_context();
      return S_OK;
    }
    apply_ascii_mode(!!reply.ascii_mode);
    *eaten = !!reply.eaten;
    if (test && (*eaten || reply.commit[0])) {
      if (!released) test_key_down_pending_ = true;
      else test_key_up_pending_ = true;
    }
    if (*eaten || reply.commit[0] || reply.composing || reply.candidate_count > 0 ||
        composition_ || (panel_ && IsWindowVisible(panel_))) {
      if (auto* edit = new (std::nothrow) Edit(this, context, reply, epoch_)) {
        HRESULT edit_status = E_FAIL;
        const auto request_status = context->RequestEditSession(
            client_, edit, TF_ES_ASYNCDONTCARE | TF_ES_READWRITE, &edit_status);
        edit->Release();
        if (FAILED(request_status) || FAILED(edit_status)) reset_context();
      }
    }
    return S_OK;
  }

  static HRESULT place_caret(ITfContext* context, TfEditCookie cookie, ITfRange* range) {
    HRESULT hr = range->Collapse(cookie, TF_ANCHOR_END);
    if (FAILED(hr)) return hr;
    TF_SELECTION sel{range, {TF_AE_NONE, FALSE}};
    return context->SetSelection(cookie, 1, &sel);
  }

  void start_composition(ITfContext* context, TfEditCookie cookie) {
    ComPtr<ITfInsertAtSelection> insert;
    ComPtr<ITfContextComposition> compositions;
    ComPtr<ITfRange> range;
    if (SUCCEEDED(context->QueryInterface(IID_PPV_ARGS(&insert))) &&
        SUCCEEDED(context->QueryInterface(IID_PPV_ARGS(&compositions))) &&
        SUCCEEDED(insert->InsertTextAtSelection(cookie, TF_IAS_QUERYONLY, nullptr,
                                               0, &range)))
      compositions->StartComposition(cookie, range.Get(), this, &composition_);
  }

  HRESULT insert_commit(ITfContext* context, TfEditCookie cookie, const wchar_t* text) {
    const auto length = static_cast<LONG>(wcslen(text));
    ComPtr<ITfRange> range;
    if (composition_) {
      auto ended = std::move(composition_);
      auto hr = ended->GetRange(&range);
      if (SUCCEEDED(hr)) hr = range->SetText(cookie, 0, text, length);
      if (SUCCEEDED(hr)) place_caret(context, cookie, range.Get());
      ended->EndComposition(cookie);
      return hr;
    }
    ComPtr<ITfInsertAtSelection> insert;
    auto hr = context->QueryInterface(IID_PPV_ARGS(&insert));
    if (SUCCEEDED(hr)) hr = insert->InsertTextAtSelection(cookie, 0, text, length, &range);
    if (SUCCEEDED(hr) && range) place_caret(context, cookie, range.Get());
    return hr;
  }

  static bool caret_rect(ITfContext* context, TfEditCookie cookie, RECT& rect) {
    TF_SELECTION selection{};
    ULONG fetched = 0;
    ComPtr<ITfContextView> view;
    BOOL clipped = FALSE;
    if (SUCCEEDED(context->GetSelection(cookie, TF_DEFAULT_SELECTION, 1,
                                        &selection, &fetched)) && fetched) {
      ComPtr<ITfRange> range;
      range.Attach(selection.range);
      if (range && SUCCEEDED(context->GetActiveView(&view)) &&
          SUCCEEDED(view->GetTextExt(cookie, range.Get(), &rect, &clipped))) {
        if (!clipped && rect.bottom > rect.top) return true;
      }
    }
    GUITHREADINFO info{};
    info.cbSize = sizeof(info);
    if (GetGUIThreadInfo(GetCurrentThreadId(), &info) && info.hwndCaret) {
      rect = info.rcCaret;
      MapWindowPoints(info.hwndCaret, nullptr, reinterpret_cast<POINT*>(&rect), 2);
      return rect.bottom > rect.top;
    }
    return false;
  }

  void ensure_dwrite(const std::wstring& font_face, uint32_t font_size, uint32_t font_weight) {
    if (!view_.d2d_factory) {
      D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
                        view_.d2d_factory.GetAddressOf());
    }
    if (!view_.dwrite_factory) {
      DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                          reinterpret_cast<IUnknown**>(view_.dwrite_factory.GetAddressOf()));
    }
    if (font_face != ui_font_face_ || font_size != ui_font_size_ ||
        font_weight != ui_font_weight_) {
      ui_font_face_ = font_face;
      ui_font_size_ = font_size;
      ui_font_weight_ = font_weight;
      view_.text_format.Reset();
      candidate_dpi_ = 0;  // Force GDI fallback font refresh too.
    }
    if (view_.dwrite_factory && !view_.text_format) {
      const float font_dip = static_cast<float>(ui_font_size_) * 96.0f / 72.0f;
      const auto weight = static_cast<DWRITE_FONT_WEIGHT>(
          std::clamp<uint32_t>(ui_font_weight_, 100, 900));
      if (SUCCEEDED(view_.dwrite_factory->CreateTextFormat(
              ui_font_face_.c_str(), nullptr, weight,
              DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
              font_dip, L"zh-TW", view_.text_format.GetAddressOf()))) {
        view_.text_format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        view_.text_format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        view_.text_format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        ComPtr<IDWriteInlineObject> ellipsis;
        if (SUCCEEDED(view_.dwrite_factory->CreateEllipsisTrimmingSign(
                view_.text_format.Get(), ellipsis.GetAddressOf()))) {
          DWRITE_TRIMMING trimming{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
          view_.text_format->SetTrimming(&trimming, ellipsis.Get());
        }
      }
    }
  }

  bool measure_dwrite(const wchar_t* text, float& width_dip, float& height_dip) {
    if (!text || !text[0] || !view_.dwrite_factory || !view_.text_format) return false;
    ComPtr<IDWriteTextLayout> layout;
    if (FAILED(view_.dwrite_factory->CreateTextLayout(
            text, static_cast<UINT32>(wcslen(text)), view_.text_format.Get(),
            4096.0f, 256.0f, layout.GetAddressOf())))
      return false;
    DWRITE_TEXT_METRICS metrics{};
    if (FAILED(layout->GetMetrics(&metrics))) return false;
    width_dip = metrics.widthIncludingTrailingWhitespace;
    height_dip = metrics.height;
    return true;
  }

  void show_candidates(ITfContext* context, TfEditCookie cookie, const Response& reply) {
    RECT caret{};
    if (reply.candidate_count == 0 || !caret_rect(context, cookie, caret)) {
      if (panel_) {
        KillTimer(panel_, kEchoHideTimerId);
        ShowWindow(panel_, SW_HIDE);
      }
      return;
    }
    if (!panel_) {
      panel_ = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"STATIC", L"",
                                WS_POPUP | SS_NOTIFY,
                                0, 0, 0, 0, nullptr, nullptr, module, nullptr);
      if (!panel_) return;
      view_.owner = this;
      if (!SetWindowSubclass(panel_, paint_candidates, 1,
                             reinterpret_cast<DWORD_PTR>(&view_))) {
        DestroyWindow(std::exchange(panel_, nullptr));
        return;
      }
      // Enable Windows 11 native rounded corners (no-op on Win10).
      const DWORD round_pref = 2;  // DWMWCP_ROUND
      view_.win11_rounded = SUCCEEDED(DwmSetWindowAttribute(
          panel_, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */,
          &round_pref, sizeof(round_pref)));
    }

    const HWND focus = GetFocus();
    const UINT window_dpi = focus ? GetDpiForWindow(focus) : 0;
    const UINT dpi = window_dpi ? window_dpi : 96;
    const float scale = static_cast<float>(dpi) / 96.0f;

    const std::wstring want_face =
        reply.font_face[0] ? std::wstring(reply.font_face) : L"Microsoft JhengHei UI";
    const uint32_t want_size =
        (reply.font_size >= 10 && reply.font_size <= 36) ? reply.font_size : 15;
    const uint32_t want_weight =
        (reply.font_weight >= 100 && reply.font_weight <= 900) ? reply.font_weight : 700;

    ensure_dwrite(want_face, want_size, want_weight);

    // Keep a GDI font ready as fallback in case Direct2D is unavailable.
    const HFONT fallback = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
    if (dpi != candidate_dpi_) {
      const HFONT font = CreateFontW(-MulDiv(static_cast<int>(ui_font_size_), dpi, 72),
                                     0, 0, 0, static_cast<int>(ui_font_weight_),
                                     FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0,
                                     CLEARTYPE_QUALITY, 0, ui_font_face_.c_str());
      SendMessageW(panel_, WM_SETFONT, reinterpret_cast<WPARAM>(font ? font : fallback), FALSE);
      if (candidate_font_) DeleteObject(candidate_font_);
      candidate_font_ = font;
      candidate_dpi_ = dpi;
    }

    MONITORINFO monitor{sizeof(monitor)};
    if (!GetMonitorInfoW(MonitorFromRect(&caret, MONITOR_DEFAULTTONEAREST), &monitor))
      return;
    const RECT work = monitor.rcWork;

    view_.count = std::min<uint32_t>(reply.candidate_count, kMaxCandidates);
    view_.highlighted = reply.highlighted;
    view_.hovered = -1;
    view_.theme_id = reply.theme_id < ARRAYSIZE(kPalettes) ? reply.theme_id : 0;
    view_.dpi = dpi;
    for (uint32_t i = 0; i < view_.count; ++i) {
      view_.items[i] = reply.candidates[i];
    }

    int width = 0;
    int height = 0;

    if (view_.d2d_factory && view_.dwrite_factory && view_.text_format) {
      float max_label = 0.0f;
      float max_text = 0.0f;
      float max_comment = 0.0f;
      float max_hint_only = 0.0f;
      float text_h = 24.0f;
      float dummy_w = 0.0f;
      measure_dwrite(L"中", dummy_w, text_h);

      for (uint32_t i = 0; i < view_.count; ++i) {
        const auto& item = view_.items[i];
        const bool hint_only = (!item.label[0] && !item.text[0] && item.comment[0]);
        float w = 0.0f, h = 0.0f;
        if (hint_only) {
          if (measure_dwrite(item.comment, w, h)) {
            max_hint_only = std::max(max_hint_only, w);
            text_h = std::max(text_h, h);
          }
          continue;
        }
        if (measure_dwrite(item.label, w, h)) {
          max_label = std::max(max_label, w);
          text_h = std::max(text_h, h);
        }
        if (measure_dwrite(item.text, w, h)) {
          max_text = std::max(max_text, w);
          text_h = std::max(text_h, h);
        }
        if (measure_dwrite(item.comment, w, h)) {
          max_comment = std::max(max_comment, w);
          text_h = std::max(text_h, h);
        }
      }

      view_.outer_pad_dip = 8.0f;
      view_.row_pad_x_dip = 11.0f;
      view_.row_pad_y_dip = 4.0f;
      view_.label_gap_dip = 7.0f;
      view_.col_gap_dip = 12.0f;
      view_.row_gap_dip = 2.0f;
      view_.label_col_dip = std::ceil(max_label);
      view_.text_col_dip = std::ceil(max_text);
      view_.row_h_dip = std::ceil(text_h) + 2.0f * view_.row_pad_y_dip;

      float content_dip = 0.0f;
      if (view_.label_col_dip > 0.0f) content_dip += view_.label_col_dip;
      if (view_.text_col_dip > 0.0f)
        content_dip += (content_dip > 0.0f ? view_.label_gap_dip : 0.0f) + view_.text_col_dip;
      if (max_comment > 0.0f)
        content_dip += (content_dip > 0.0f ? view_.col_gap_dip : 0.0f) + std::ceil(max_comment);
      content_dip = std::max(content_dip, std::ceil(max_hint_only));

      const float work_w_dip = static_cast<float>(work.right - work.left) / scale - 16.0f;
      const float work_h_dip = static_cast<float>(work.bottom - work.top) / scale;
      const float max_w_dip = std::max(120.0f, work_w_dip);
      const float total_w_dip = std::min(
          max_w_dip, std::max(84.0f, content_dip + 2.0f * (view_.outer_pad_dip + view_.row_pad_x_dip)));
      const float total_h_dip = std::min(
          work_h_dip,
          2.0f * view_.outer_pad_dip + static_cast<float>(view_.count) * view_.row_h_dip +
              static_cast<float>(std::max(0, static_cast<int>(view_.count) - 1)) * view_.row_gap_dip);

      float y_dip = view_.outer_pad_dip;
      for (uint32_t i = 0; i < view_.count; ++i) {
        view_.row_dips[i] = D2D1::RectF(
            view_.outer_pad_dip, y_dip, total_w_dip - view_.outer_pad_dip, y_dip + view_.row_h_dip);
        view_.row_rects[i] = {
            static_cast<LONG>(std::floor(view_.row_dips[i].left * scale)),
            static_cast<LONG>(std::floor(view_.row_dips[i].top * scale)),
            static_cast<LONG>(std::ceil(view_.row_dips[i].right * scale)),
            static_cast<LONG>(std::ceil(view_.row_dips[i].bottom * scale)),
        };
        y_dip += view_.row_h_dip + view_.row_gap_dip;
      }

      width = static_cast<int>(std::ceil(total_w_dip * scale));
      height = static_cast<int>(std::ceil(total_h_dip * scale));
      view_.outer_pad = scale_dpi(8, dpi);
      view_.row_pad_x = scale_dpi(10, dpi);
      view_.row_pad_y = scale_dpi(4, dpi);
      view_.col_gap = scale_dpi(12, dpi);
      view_.label_col_w = static_cast<int>(std::ceil(view_.label_col_dip * scale));
      view_.text_col_w = static_cast<int>(std::ceil(view_.text_col_dip * scale));
      view_.row_h = static_cast<int>(std::ceil(view_.row_h_dip * scale));
    } else {
      view_.outer_pad = scale_dpi(8, dpi);
      view_.row_pad_x = scale_dpi(10, dpi);
      view_.row_pad_y = scale_dpi(4, dpi);
      view_.col_gap = scale_dpi(12, dpi);

      int max_label_w = 0;
      int max_text_w = 0;
      int max_comment_w = 0;
      int text_h = scale_dpi(22, dpi);

      if (HDC dc = GetDC(panel_)) {
        const auto old_font = SelectObject(dc, candidate_font_ ? candidate_font_ : fallback);
        TEXTMETRICW tm{};
        if (GetTextMetricsW(dc, &tm) && tm.tmHeight > 0) text_h = tm.tmHeight;
        for (uint32_t i = 0; i < view_.count; ++i) {
          const auto& item = view_.items[i];
          SIZE sz{};
          if (item.label[0] && GetTextExtentPoint32W(dc, item.label, static_cast<int>(wcslen(item.label)), &sz))
            max_label_w = std::max<int>(max_label_w, sz.cx);
          if (item.text[0] && GetTextExtentPoint32W(dc, item.text, static_cast<int>(wcslen(item.text)), &sz))
            max_text_w = std::max<int>(max_text_w, sz.cx);
          if (item.comment[0] && GetTextExtentPoint32W(dc, item.comment, static_cast<int>(wcslen(item.comment)), &sz))
            max_comment_w = std::max<int>(max_comment_w, sz.cx);
        }
        SelectObject(dc, old_font);
        ReleaseDC(panel_, dc);
      }

      view_.label_col_w = max_label_w;
      view_.text_col_w = max_text_w;
      view_.row_h = text_h + 2 * view_.row_pad_y;

      int content_w = 0;
      if (max_label_w > 0) content_w += max_label_w;
      if (max_text_w > 0) content_w += (content_w > 0 ? scale_dpi(7, dpi) : 0) + max_text_w;
      if (max_comment_w > 0) content_w += (content_w > 0 ? view_.col_gap : 0) + max_comment_w;

      const int max_w = std::max<int>(scale_dpi(120, dpi), static_cast<int>(work.right - work.left - scale_dpi(16, dpi)));
      width = std::min(max_w, std::max(scale_dpi(84, dpi), content_w + 2 * (view_.outer_pad + view_.row_pad_x)));
      const int row_gap = scale_dpi(2, dpi);
      height = std::min<int>(
          static_cast<int>(work.bottom - work.top),
          2 * view_.outer_pad + static_cast<int>(view_.count) * view_.row_h +
              std::max(0, static_cast<int>(view_.count) - 1) * row_gap);

      int y_cur = view_.outer_pad;
      for (uint32_t i = 0; i < view_.count; ++i) {
        view_.row_rects[i] = {view_.outer_pad, y_cur, width - view_.outer_pad, y_cur + view_.row_h};
        y_cur += view_.row_h + row_gap;
      }
    }

    const LONG x = std::clamp(caret.left, work.left, work.right - width);
    const LONG y = caret.bottom + height + scale_dpi(4, dpi) <= work.bottom
                       ? caret.bottom + scale_dpi(4, dpi)
                       : std::max(work.top, caret.top - height - scale_dpi(4, dpi));
    SetWindowPos(panel_, HWND_TOPMOST, x, y, width, height,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(panel_, nullptr, FALSE);
    KillTimer(panel_, kEchoHideTimerId);
    const bool is_root_echo =
        (view_.count == 1 && !view_.items[0].label[0] && !view_.items[0].text[0] &&
         view_.items[0].comment[0] &&
         view_.items[0].comment[0] != L'\xFF3B' && view_.items[0].comment[0] != L'\x3014');
    if (is_root_echo) {
      SetTimer(panel_, kEchoHideTimerId, kEchoHideMs, nullptr);
    }
  }
};

bool paint_candidates_d2d(HWND window, CandidateViewState* state, int w, int h) {
  if (!state || !state->d2d_factory || !state->text_format || w <= 0 || h <= 0) return false;
  const D2D1_SIZE_U pixel_size = D2D1::SizeU(static_cast<UINT32>(w), static_cast<UINT32>(h));
  if (!state->render_target) {
    D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
        static_cast<float>(state->dpi), static_cast<float>(state->dpi));
    D2D1_HWND_RENDER_TARGET_PROPERTIES hwnd_props =
        D2D1::HwndRenderTargetProperties(window, pixel_size, D2D1_PRESENT_OPTIONS_NONE);
    if (FAILED(state->d2d_factory->CreateHwndRenderTarget(
            props, hwnd_props, state->render_target.GetAddressOf())))
      return false;
    state->render_target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
  } else {
    state->render_target->SetDpi(static_cast<float>(state->dpi), static_cast<float>(state->dpi));
    const auto cur = state->render_target->GetPixelSize();
    if (cur.width != pixel_size.width || cur.height != pixel_size.height) {
      if (FAILED(state->render_target->Resize(pixel_size))) {
        state->release_d2d_target();
        return false;
      }
    }
  }

  ID2D1HwndRenderTarget* rt = state->render_target.Get();
  const Palette& pal = palette_for(state->theme_id);
  ComPtr<ID2D1SolidColorBrush> hilite_bg_brush;
  ComPtr<ID2D1SolidColorBrush> accent_bar_brush;
  ComPtr<ID2D1SolidColorBrush> hover_bg_brush;
  ComPtr<ID2D1SolidColorBrush> num_normal_brush;
  ComPtr<ID2D1SolidColorBrush> num_hilite_brush;
  ComPtr<ID2D1SolidColorBrush> text_normal_brush;
  ComPtr<ID2D1SolidColorBrush> text_hilite_brush;
  ComPtr<ID2D1SolidColorBrush> comment_normal_brush;
  ComPtr<ID2D1SolidColorBrush> comment_hilite_brush;
  ComPtr<ID2D1SolidColorBrush> hint_muted_brush;
  ComPtr<ID2D1SolidColorBrush> border_brush;
  if (FAILED(rt->CreateSolidColorBrush(to_d2d_color(pal.hilite_bg), hilite_bg_brush.GetAddressOf())) ||
      FAILED(rt->CreateSolidColorBrush(to_d2d_color(pal.accent_bar), accent_bar_brush.GetAddressOf())) ||
      FAILED(rt->CreateSolidColorBrush(to_d2d_color(kHoverBgColor), hover_bg_brush.GetAddressOf())) ||
      FAILED(rt->CreateSolidColorBrush(to_d2d_color(pal.num_normal), num_normal_brush.GetAddressOf())) ||
      FAILED(rt->CreateSolidColorBrush(to_d2d_color(pal.num_hilite), num_hilite_brush.GetAddressOf())) ||
      FAILED(rt->CreateSolidColorBrush(to_d2d_color(pal.text_normal), text_normal_brush.GetAddressOf())) ||
      FAILED(rt->CreateSolidColorBrush(to_d2d_color(pal.text_hilite), text_hilite_brush.GetAddressOf())) ||
      FAILED(rt->CreateSolidColorBrush(to_d2d_color(pal.comment_normal), comment_normal_brush.GetAddressOf())) ||
      FAILED(rt->CreateSolidColorBrush(to_d2d_color(pal.comment_hilite), comment_hilite_brush.GetAddressOf())) ||
      FAILED(rt->CreateSolidColorBrush(to_d2d_color(kHintMutedColor), hint_muted_brush.GetAddressOf())) ||
      FAILED(rt->CreateSolidColorBrush(to_d2d_color(kBorderColor), border_brush.GetAddressOf())))
    return false;

  rt->BeginDraw();
  rt->Clear(to_d2d_color(kBgColor));

  const auto dip_size = rt->GetSize();
  if (!state->win11_rounded) {
    rt->DrawRectangle(D2D1::RectF(0.5f, 0.5f, dip_size.width - 0.5f, dip_size.height - 0.5f),
                      border_brush.Get(), 1.0f);
  }

  constexpr float kPillRadius = 6.0f;
  for (uint32_t i = 0; i < state->count; ++i) {
    const auto& item = state->items[i];
    const D2D1_RECT_F& r = state->row_dips[i];
    const bool is_hilite = (static_cast<int32_t>(i) == state->highlighted);
    const bool is_hover = (!is_hilite && static_cast<int32_t>(i) == state->hovered);
    const bool is_hint_only = (!item.text[0] && !item.label[0]);

    if (is_hilite || is_hover) {
      rt->FillRoundedRectangle(D2D1::RoundedRect(r, kPillRadius, kPillRadius),
                               is_hilite ? hilite_bg_brush.Get() : hover_bg_brush.Get());
      if (is_hilite) {
        const D2D1_RECT_F bar = D2D1::RectF(r.left, r.top + 3.0f, r.left + 3.0f, r.bottom - 3.0f);
        rt->FillRoundedRectangle(D2D1::RoundedRect(bar, 1.5f, 1.5f), accent_bar_brush.Get());
      }
    }

    if (is_hint_only) {
      if (item.comment[0]) {
        const float left_x = r.left + state->row_pad_x_dip;
        const float right_x = std::max(left_x, r.right - state->row_pad_x_dip);
        const wchar_t* bracket = (state->count == 1) ? wcschr(item.comment, L'\xFF3B') : nullptr;
        if (!bracket && state->count == 1) bracket = wcschr(item.comment, L'\x3014');
        if (bracket && bracket > item.comment && state->dwrite_factory) {
          const UINT32 prefix_len = static_cast<UINT32>(bracket - item.comment);
          float prefix_w = 0.0f;
          ComPtr<IDWriteTextLayout> layout;
          if (SUCCEEDED(state->dwrite_factory->CreateTextLayout(
                  item.comment, prefix_len, state->text_format.Get(), 4096.0f, 512.0f, &layout))) {
            DWRITE_TEXT_METRICS m{};
            if (SUCCEEDED(layout->GetMetrics(&m))) {
              prefix_w = std::ceil(m.widthIncludingTrailingWhitespace);
            }
          }
          const D2D1_RECT_F pr = D2D1::RectF(left_x, r.top, std::min(right_x, left_x + prefix_w + 4.0f), r.bottom);
          rt->DrawText(item.comment, prefix_len, state->text_format.Get(), pr,
                       text_hilite_brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
          const float sx = std::min(right_x, left_x + prefix_w);
          const D2D1_RECT_F sr = D2D1::RectF(sx, r.top, right_x, r.bottom);
          rt->DrawText(bracket, static_cast<UINT32>(wcslen(bracket)), state->text_format.Get(), sr,
                       comment_hilite_brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        } else {
          const D2D1_RECT_F cr = D2D1::RectF(left_x, r.top, right_x, r.bottom);
          ID2D1SolidColorBrush* brush = (state->count == 1)
              ? comment_hilite_brush.Get() : hint_muted_brush.Get();
          rt->DrawText(item.comment, static_cast<UINT32>(wcslen(item.comment)),
                       state->text_format.Get(), cr, brush, D2D1_DRAW_TEXT_OPTIONS_CLIP);
        }
      }
      continue;
    }

    float x = r.left + state->row_pad_x_dip;
    if (state->label_col_dip > 0.0f) {
      if (item.label[0]) {
        const D2D1_RECT_F lr = D2D1::RectF(x, r.top, x + state->label_col_dip + 2.0f, r.bottom);
        rt->DrawText(item.label, static_cast<UINT32>(wcslen(item.label)),
                     state->text_format.Get(), lr,
                     is_hilite ? num_hilite_brush.Get() : num_normal_brush.Get(),
                     D2D1_DRAW_TEXT_OPTIONS_CLIP);
      }
      x += state->label_col_dip + state->label_gap_dip;
    }

    if (state->text_col_dip > 0.0f) {
      if (item.text[0]) {
        const D2D1_RECT_F tr = D2D1::RectF(x, r.top, x + state->text_col_dip + 2.0f, r.bottom);
        rt->DrawText(item.text, static_cast<UINT32>(wcslen(item.text)),
                     state->text_format.Get(), tr,
                     is_hilite ? text_hilite_brush.Get() : text_normal_brush.Get(),
                     D2D1_DRAW_TEXT_OPTIONS_CLIP);
      }
      x += state->text_col_dip + state->col_gap_dip;
    }

    if (item.comment[0]) {
      const D2D1_RECT_F cr = D2D1::RectF(x, r.top, std::max(x, r.right - state->row_pad_x_dip), r.bottom);
      rt->DrawText(item.comment, static_cast<UINT32>(wcslen(item.comment)),
                   state->text_format.Get(), cr,
                   is_hilite ? comment_hilite_brush.Get() : comment_normal_brush.Get(),
                   D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
  }

  const HRESULT hr = rt->EndDraw();
  if (hr == D2DERR_RECREATE_TARGET) {
    state->release_d2d_target();
    InvalidateRect(window, nullptr, FALSE);
  }
  return SUCCEEDED(hr);
}

LRESULT CALLBACK paint_candidates(HWND window, UINT message, WPARAM wparam, LPARAM lparam,
                                   UINT_PTR id, DWORD_PTR data) {
  auto* state = reinterpret_cast<CandidateViewState*>(data);
  if (message == WM_ERASEBKGND) return 1;
  if (message == WM_NCDESTROY) {
    if (state) state->release_d2d_target();
    RemoveWindowSubclass(window, paint_candidates, id);
    return DefSubclassProc(window, message, wparam, lparam);
  }
  if (message == WM_MOUSEACTIVATE) return MA_NOACTIVATE;

  if (state && message == WM_MOUSEMOVE) {
    if (!state->tracking_mouse) {
      TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, window, 0};
      TrackMouseEvent(&tme);
      state->tracking_mouse = true;
    }
    const POINT pt{static_cast<short>(LOWORD(lparam)), static_cast<short>(HIWORD(lparam))};
    int32_t hit = -1;
    for (uint32_t i = 0; i < state->count; ++i) {
      if (PtInRect(&state->row_rects[i], pt) && state->items[i].text[0]) {
        hit = static_cast<int32_t>(i);
        break;
      }
    }
    if (hit != state->hovered) {
      state->hovered = hit;
      InvalidateRect(window, nullptr, FALSE);
    }
    return 0;
  }

  if (state && message == WM_MOUSELEAVE) {
    state->tracking_mouse = false;
    if (state->hovered != -1) {
      state->hovered = -1;
      InvalidateRect(window, nullptr, FALSE);
    }
    return 0;
  }

  if (state && message == WM_TIMER && wparam == kEchoHideTimerId) {
    KillTimer(window, kEchoHideTimerId);
    if (state->owner) {
      state->owner->dismiss_root_echo();
    } else {
      ShowWindow(window, SW_HIDE);
    }
    return 0;
  }

  if (state && message == WM_LBUTTONDOWN) {
    const POINT pt{static_cast<short>(LOWORD(lparam)), static_cast<short>(HIWORD(lparam))};
    for (uint32_t i = 0; i < state->count; ++i) {
      if (PtInRect(&state->row_rects[i], pt) && state->items[i].text[0] && state->owner) {
        state->owner->select_candidate_by_click(static_cast<int>(i));
        break;
      }
    }
    return 0;
  }

  if (message != WM_PAINT || !state) return DefSubclassProc(window, message, wparam, lparam);

  PAINTSTRUCT paint{};
  const HDC screen_dc = BeginPaint(window, &paint);
  RECT area{};
  GetClientRect(window, &area);
  const int w = area.right - area.left;
  const int h = area.bottom - area.top;

  if (paint_candidates_d2d(window, state, w, h)) {
    EndPaint(window, &paint);
    return 0;
  }

  HDC dc = CreateCompatibleDC(screen_dc);
  HBITMAP bmp = dc ? CreateCompatibleBitmap(screen_dc, std::max(1, w), std::max(1, h)) : nullptr;
  HGDIOBJ old_bmp = (dc && bmp) ? SelectObject(dc, bmp) : nullptr;
  const HDC target = (dc && bmp) ? dc : screen_dc;

  // Fill background + subtle 1px border (GDI fallback)
  HBRUSH bg_brush = CreateSolidBrush(kBgColor);
  FillRect(target, &area, bg_brush);
  DeleteObject(bg_brush);
  if (!state->win11_rounded) {
    HPEN border_pen = CreatePen(PS_SOLID, 1, kBorderColor);
    HGDIOBJ old_pen = SelectObject(target, border_pen);
    HGDIOBJ old_brush = SelectObject(target, GetStockObject(NULL_BRUSH));
    Rectangle(target, 0, 0, w, h);
    SelectObject(target, old_brush);
    SelectObject(target, old_pen);
    DeleteObject(border_pen);
  }

  const auto font = reinterpret_cast<HFONT>(SendMessageW(window, WM_GETFONT, 0, 0));
  const auto old_font = font ? SelectObject(target, font) : nullptr;
  SetBkMode(target, TRANSPARENT);

  const Palette& pal = palette_for(state->theme_id);
  const int radius = scale_dpi(6, state->dpi);
  const int label_gap = scale_dpi(7, state->dpi);
  const int bar_w = std::max(2, scale_dpi(3, state->dpi));

  for (uint32_t i = 0; i < state->count; ++i) {
    const auto& item = state->items[i];
    const RECT& r = state->row_rects[i];
    const bool is_hilite = (static_cast<int32_t>(i) == state->highlighted);
    const bool is_hover = (!is_hilite && static_cast<int32_t>(i) == state->hovered);
    const bool is_hint_only = (!item.text[0] && !item.label[0]);

    if (is_hilite || is_hover) {
      HBRUSH pill = CreateSolidBrush(is_hilite ? pal.hilite_bg : kHoverBgColor);
      HPEN null_pen = CreatePen(PS_NULL, 0, 0);
      HGDIOBJ p0 = SelectObject(target, null_pen);
      HGDIOBJ b0 = SelectObject(target, pill);
      RoundRect(target, r.left, r.top, r.right, r.bottom, radius, radius);
      SelectObject(target, b0);
      SelectObject(target, p0);
      DeleteObject(null_pen);
      DeleteObject(pill);
      if (is_hilite) {
        HBRUSH bar = CreateSolidBrush(pal.accent_bar);
        RECT br{r.left, r.top + 3, r.left + bar_w, r.bottom - 3};
        FillRect(target, &br, bar);
        DeleteObject(bar);
      }
    }

    const int text_top = r.top + state->row_pad_y;
    if (is_hint_only) {
      if (item.comment[0]) {
        const int left_x = r.left + state->row_pad_x;
        const int right_x = r.right - state->row_pad_x;
        const wchar_t* bracket = (state->count == 1) ? wcschr(item.comment, L'\xFF3B') : nullptr;
        if (!bracket && state->count == 1) bracket = wcschr(item.comment, L'\x3014');
        if (bracket && bracket > item.comment) {
          const int prefix_len = static_cast<int>(bracket - item.comment);
          SIZE sz{};
          GetTextExtentPoint32W(target, item.comment, prefix_len, &sz);
          SetTextColor(target, pal.text_hilite);
          RECT pr{left_x, text_top, std::min<int>(right_x, left_x + static_cast<int>(sz.cx) + 2), r.bottom};
          DrawTextW(target, item.comment, prefix_len, &pr, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
          SetTextColor(target, pal.comment_hilite);
          RECT sr{std::min<int>(right_x, left_x + static_cast<int>(sz.cx)), text_top, right_x, r.bottom};
          DrawTextW(target, bracket, -1, &sr, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
        } else {
          SetTextColor(target, state->count == 1 ? pal.comment_hilite : kHintMutedColor);
          RECT cr{left_x, text_top, right_x, r.bottom};
          DrawTextW(target, item.comment, -1, &cr, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
        }
      }
      continue;
    }

    int x = r.left + state->row_pad_x;
    if (state->label_col_w > 0) {
      if (item.label[0]) {
        SetTextColor(target, is_hilite ? pal.num_hilite : pal.num_normal);
        RECT lr{x, text_top, x + state->label_col_w, r.bottom};
        DrawTextW(target, item.label, -1, &lr, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
      }
      x += state->label_col_w + label_gap;
    }

    if (state->text_col_w > 0) {
      if (item.text[0]) {
        SetTextColor(target, is_hilite ? pal.text_hilite : pal.text_normal);
        RECT tr{x, text_top, x + state->text_col_w, r.bottom};
        DrawTextW(target, item.text, -1, &tr, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
      }
      x += state->text_col_w + state->col_gap;
    }

    if (item.comment[0]) {
      SetTextColor(target, is_hilite ? pal.comment_hilite : pal.comment_normal);
      RECT cr{x, text_top, r.right - state->row_pad_x, r.bottom};
      DrawTextW(target, item.comment, -1, &cr, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    }
  }

  if (old_font) SelectObject(target, old_font);
  if (dc && bmp) {
    BitBlt(screen_dc, 0, 0, w, h, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old_bmp);
    DeleteObject(bmp);
    DeleteDC(dc);
  }
  EndPaint(window, &paint);
  return 0;
}

Edit::Edit(TextService* owner, ITfContext* context, const Response& reply, uint64_t epoch)
    : owner_(owner), context_(context), reply_(reply), epoch_(epoch) {
  owner_->AddRef();
}
Edit::~Edit() { owner_->Release(); }
HRESULT Edit::QueryInterface(REFIID iid, void** result) {
  if (!result) return E_POINTER;
  *result = nullptr;
  if (iid != IID_IUnknown && iid != IID_ITfEditSession) return E_NOINTERFACE;
  *result = static_cast<ITfEditSession*>(this);
  AddRef();
  return S_OK;
}
HRESULT Edit::DoEditSession(TfEditCookie cookie) {
  return owner_->apply(context_.Get(), cookie, reply_, epoch_);
}

class Factory final : public IClassFactory {
 public:
  Factory() { ++tip_objects; }
  ~Factory() { --tip_objects; }
  STDMETHODIMP QueryInterface(REFIID iid, void** result) override {
    if (!result) return E_POINTER;
    *result = nullptr;
    if (iid != IID_IUnknown && iid != IID_IClassFactory) return E_NOINTERFACE;
    *result = static_cast<IClassFactory*>(this);
    AddRef();
    return S_OK;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return ++refs_; }
  STDMETHODIMP_(ULONG) Release() override {
    const auto count = --refs_;
    if (!count) delete this;
    return count;
  }
  STDMETHODIMP CreateInstance(IUnknown* outer, REFIID iid, void** result) override {
    if (outer) return CLASS_E_NOAGGREGATION;
    auto* service = new (std::nothrow) TextService;
    if (!service) return E_OUTOFMEMORY;
    const auto hr = service->QueryInterface(iid, result);
    service->Release();
    return hr;
  }
  STDMETHODIMP LockServer(BOOL lock) override {
    if (lock) ++tip_objects;
    else --tip_objects;
    return S_OK;
  }
 private:
  ULONG refs_ = 1;
};
}  // namespace

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
  if (reason == DLL_PROCESS_ATTACH) module = instance;
  return TRUE;
}
STDAPI DllCanUnloadNow() {
  return tip_objects == 0 ? S_OK : S_FALSE;
}
STDAPI DllGetClassObject(
    REFCLSID clsid, REFIID iid, void** result) {
  if (clsid != kService) return CLASS_E_CLASSNOTAVAILABLE;
  auto* factory = new (std::nothrow) Factory;
  if (!factory) return E_OUTOFMEMORY;
  const auto hr = factory->QueryInterface(iid, result);
  factory->Release();
  return hr;
}
