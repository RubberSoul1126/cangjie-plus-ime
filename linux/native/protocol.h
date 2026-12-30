#pragma once
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

namespace cangjie {

constexpr uint32_t kProtocol = 2;
constexpr int kMaxCandidates = 9;
constexpr char kVersion[] = "1.1-beta3";

// X11 / Rime modifier masks
constexpr int32_t kShift = 1 << 0;
constexpr int32_t kLock = 1 << 1;
constexpr int32_t kControl = 1 << 2;
constexpr int32_t kAlt = 1 << 3;
constexpr int32_t kSuper = 1 << 6;
constexpr int32_t kRelease = 1 << 30;

enum class Operation : uint32_t {
  Open = 0,
  Key = 1,
  Clear = 2,
  Close = 3,
  Select = 4,
  ToggleAscii = 5,
};

struct CandidateItem {
  char label[32]{};
  char text[256]{};
  char comment[256]{};
};

struct Request {
  uint32_t version = kProtocol;
  Operation operation = Operation::Open;
  uint64_t session = 0;
  int32_t key = 0;
  int32_t modifiers = 0;
};

struct Response {
  uint32_t version = kProtocol;
  uint32_t ok = 0;
  uint64_t session = 0;
  uint32_t eaten = 0;
  uint32_t composing = 0;
  uint32_t ascii_mode = 0;
  uint32_t candidate_count = 0;
  int32_t highlighted = -1;
  uint32_t theme_id = 0;
  uint32_t ui_changed = 0;
  char commit[2048]{};
  char preedit[512]{};
  char preview[512]{};
  CandidateItem candidates[kMaxCandidates]{};
};

inline std::string default_socket_path() {
  if (const char* runtime = std::getenv("XDG_RUNTIME_DIR"); runtime && runtime[0]) {
    std::string path = std::string(runtime) + "/cangjie-plus-v2.sock";
    if (path.size() < sizeof(sockaddr_un::sun_path)) return path;
  }
  return "/tmp/cangjie-plus-v2-" + std::to_string(static_cast<unsigned long>(getuid())) + ".sock";
}

inline bool send_all(int fd, const void* data, size_t len) {
  const auto* ptr = static_cast<const uint8_t*>(data);
  size_t sent = 0;
  while (sent < len) {
    ssize_t n = send(fd, ptr + sent, len - sent, MSG_NOSIGNAL);
    if (n < 0) {
      if (errno == EINTR) continue;
      return false;
    }
    if (n == 0) return false;
    sent += static_cast<size_t>(n);
  }
  return true;
}

inline bool recv_all(int fd, void* data, size_t len) {
  auto* ptr = static_cast<uint8_t*>(data);
  size_t got = 0;
  while (got < len) {
    ssize_t n = recv(fd, ptr + got, len - got, 0);
    if (n < 0) {
      if (errno == EINTR) continue;
      return false;
    }
    if (n == 0) return false;
    got += static_cast<size_t>(n);
  }
  return true;
}

inline bool exchange(const std::string& socket_path, const Request& request,
                     Response& response, int timeout_ms = 200) {
  if (socket_path.empty() || socket_path.size() >= sizeof(sockaddr_un::sun_path))
    return false;
  int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
  if (fd < 0) return false;

  timeval tv{};
  tv.tv_sec = timeout_ms / 1000;
  tv.tv_usec = (timeout_ms % 1000) * 1000;
  setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
  setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

  sockaddr_un addr{};
  addr.sun_family = AF_UNIX;
  std::strncpy(addr.sun_path, socket_path.c_str(), sizeof(addr.sun_path) - 1);

  bool ok = false;
  if (connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0) {
    if (send_all(fd, &request, sizeof(request)) &&
        recv_all(fd, &response, sizeof(response))) {
      ok = (response.version == kProtocol && response.ok != 0);
    }
  }
  close(fd);
  return ok;
}

}  // namespace cangjie
