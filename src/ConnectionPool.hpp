#pragma once
#include <array>
#include <string_view>
#include <vector>
#include <cstddef>
#include <netinet/in.h>
#include <unistd.h>

struct Connection {
  int socket_fd{-1};
  sockaddr_in addr{};
  std::array<char, 1024 * 64> recv_buffer{};
  size_t bytes_received{0};
  std::string_view response{};
  size_t bytes_sent{0};

  void prepare(int new_fd, sockaddr_in new_addr);
  std::string_view get_request_raw() const;
  ssize_t recv_some();
  ssize_t send_some();
  bool request_complete(ssize_t last_recv_size);
  bool response_complete(ssize_t last_send_size);
};

class ConnectionPool {
private:
  std::vector<Connection> pool;
  std::vector<int> free_stack;

public:
  ConnectionPool(int count);
  ~ConnectionPool();
  Connection* acquire() noexcept;
  void release(Connection* conn) noexcept;
};
