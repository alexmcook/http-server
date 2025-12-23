#include "HttpServer.hpp"

bool HttpServer::set_non_blocking(int fd) {
  int flags = fcntl(fd, F_GETFL, 0);
  if (flags == -1) {
    std::cerr << "Failed to get file descriptor flags" << std::endl;
    return false;
  }
  if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
    std::cerr << "Failed to set non-blocking mode" << std::endl;
    return false;
  }
  return true;
};

void HttpServer::init() {
  server_fd = socket(AF_INET, SOCK_STREAM, 0);
  if (server_fd < 0) {
    std::cerr << "Socket creation failed" << std::endl;
    return;
  }

  set_non_blocking(server_fd);

  server_addr.sin_family = AF_INET;
  server_addr.sin_addr.s_addr = INADDR_ANY;
  server_addr.sin_port = htons(8080);

  int opt = 1;
  if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
    std::cerr << "Set socket options failed" << std::endl;
    close(server_fd);
    return;
  }

  if (bind(server_fd, reinterpret_cast<struct sockaddr*>(&server_addr), sizeof(server_addr)) < 0) {
    std::cerr << "Bind failed" << std::endl;
    close(server_fd);
    return;
  }

  if (listen(server_fd, SOMAXCONN) < 0) {
    std::cerr << "Listen failed" << std::endl;
    close(server_fd);
    return;
  }

  epoll_fd  = epoll_create1(0);
  if (epoll_fd < 0) {
    std::cerr << "Epoll creation failed" << std::endl;
    close(server_fd);
    return;
  }

  struct epoll_event event{};
  event.events = EPOLLIN;
  event.data.fd = server_fd;

  if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, server_fd, &event) < 0) {
    std::cerr << "Epoll ctl failed" << std::endl;
    close(server_fd);
    close(epoll_fd);
    return;
  }

}


HttpServer::HttpServer() {
  init();
  const char* response = "HTTP/1.1 200 OK\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";

  while (true) {
    int num_fds = epoll_wait(epoll_fd, events, 64, -1); // Wait for activity

    for (int i = 0; i < num_fds; ++i) {
      if (events[i].data.fd == server_fd) {

        sockaddr_in addr{};
        socklen_t addr_len = sizeof(addr);

        int client_fd = accept(server_fd, reinterpret_cast<struct sockaddr*>(&addr), &addr_len);
        if (client_fd < 0) {
          std::cerr << "Accept failed" << std::endl;
          continue;
        }

        Connection* conn = pool.acquire(); // Acquire a connection from the pool
        if (!conn) {
          std::cerr << "No available connections in the pool" << std::endl;
          close(client_fd);
          continue;
        } 

        conn->prepare(client_fd, addr);
        ssize_t received = conn->recv_some();
        if (received < 0) {
          std::cerr << "Receive failed" << std::endl;
          pool.release(conn);
          close(client_fd);
          continue;
        }
        conn->response = response;
        ssize_t sent = conn->send_some();
        if (sent < 0) {
          std::cerr << "Send failed" << std::endl;
          pool.release(conn);
          close(client_fd);
          continue;
        }

        close(client_fd);
        pool.release(conn);
      }
    }
  }
}
