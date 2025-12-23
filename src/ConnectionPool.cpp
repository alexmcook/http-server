#include "ConnectionPool.hpp"

void Connection::prepare(int new_fd, sockaddr_in new_addr) {
  socket_fd = new_fd;
  addr = new_addr;
  bytes_received = 0;
  bytes_sent = 0;
}

std::string_view Connection::get_request_raw() const {
  return {recv_buffer.data(), bytes_received};
}

ConnectionPool::ConnectionPool(int count) {
  pool.resize(count);
  free_stack.reserve(count);
  for (int i = count - 1; i >= 0; --i) {
    free_stack.push_back(i);
  }
}

ConnectionPool::~ConnectionPool() {
  for (auto& conn : pool) {
    if (conn.socket_fd != -1) {
      close(conn.socket_fd);
    }
  }
}

Connection* ConnectionPool::acquire() noexcept {
  if (free_stack.empty()) {
    return nullptr; // No available connections
  }
  int idx = free_stack.back();
  free_stack.pop_back();
  return &pool[idx];
}

void ConnectionPool::release(Connection* conn) noexcept {
  int idx = conn - &pool[0]; // Calculate index in pool
  free_stack.push_back(idx);
}

ssize_t Connection::recv_some() {
  ssize_t received = recv(socket_fd, recv_buffer.data() + bytes_received, recv_buffer.size() - bytes_received, MSG_NOSIGNAL);
  if (received > 0) {
    bytes_received += received;
  }
  return received;
}

ssize_t Connection::send_some() {
  ssize_t sent = send(socket_fd, response.data() + bytes_sent, response.size() - bytes_sent, MSG_NOSIGNAL);
  if (sent > 0) {
    bytes_sent += sent;
  }
  return sent;
}

bool Connection::request_complete(ssize_t last_recv_size) {
  if (last_recv_size <= 0) {
    return false;
  }

  ssize_t start = (bytes_received > last_recv_size + 3)
                  ? (bytes_received - last_recv_size - 3)
                  : 0;

  std::string_view window{recv_buffer.data() + start, bytes_received - start};
  if (window.find("\r\n\r\n") != std::string_view::npos) {
    return true;
  }

  return false;
}

bool Connection::response_complete(ssize_t last_send_size) {
  return bytes_sent >= response.size();
}
