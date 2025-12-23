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

void HttpServer::handle_connection() {
  sockaddr_in addr{};
  socklen_t addr_len = sizeof(addr);

  int client_fd = accept(server_fd, reinterpret_cast<struct sockaddr*>(&addr), &addr_len);
  if (client_fd < 0) {
    std::cerr << "Accept failed" << std::endl;
    return;
  }

  set_non_blocking(client_fd);

  Connection* conn = pool.acquire(); // Acquire a connection from the pool
  if (!conn) {
    std::cerr << "No available connections in the pool" << std::endl;
    close(client_fd);
    return;
  } 

  conn->prepare(client_fd, addr);

  struct epoll_event ev{};
  ev.events = EPOLLIN | EPOLLRDHUP | EPOLLHUP | EPOLLERR;
  ev.data.ptr = conn;
  if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, client_fd, &ev) < 0) {
    std::cerr << "Epoll ctl add failed" << std::endl;
    close(client_fd);
    pool.release(conn);
  }
}

void HttpServer::handle_read_event(Connection* conn) {
  ssize_t received = conn->recv_some();
  if (received < 0) {
    if (errno != EAGAIN && errno != EWOULDBLOCK) {
      std::cerr << "Receive failed" << std::endl;
      close(conn->socket_fd);
      pool.release(conn);
    } else {
      return; // No data available
    }
  }

  if (conn->request_complete(received)) {
    struct epoll_event ev;
    ev.events = EPOLLOUT | EPOLLRDHUP | EPOLLHUP | EPOLLERR;
    ev.data.ptr = conn;
    if (epoll_ctl(epoll_fd, EPOLL_CTL_MOD, conn->socket_fd, &ev) < 0) {
      std::cerr << "Epoll ctl mod failed" << std::endl;
      close(conn->socket_fd);
      pool.release(conn);
    }
  }
}

void HttpServer::handle_write_event(Connection* conn, const std::string_view& response) {
  conn->response = response;

  ssize_t sent = conn->send_some();
  if (sent < 0) {
    std::cerr << "Send failed" << std::endl;
    close(conn->socket_fd);
    pool.release(conn);
    return;
  }

  if (conn->response_complete(sent)) {
    // Connection: Close
    close(conn->socket_fd);
    pool.release(conn);

    // Connection: Keep-Alive (NYI)
    // struct epoll_event ev;
    // ev.events = EPOLLIN | EPOLLRDHUP | EPOLLHUP | EPOLLERR;
    // ev.data.ptr = conn;
    // if (epoll_ctl(epoll_fd, EPOLL_CTL_MOD, conn->socket_fd, &ev) < 0) {
    //   std::cerr << "Epoll ctl mod failed" << std::endl;
    //   close(conn->socket_fd);
    //   pool.release(conn);
    // }
  }
}

HttpServer::HttpServer() {
  init();
  const char* response = "HTTP/1.1 200 OK\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";

  while (true) {
    int num_fds = epoll_wait(epoll_fd, events, 64, -1); // Wait for activity

    for (int i = 0; i < num_fds; ++i) {
      if (events[i].data.fd == server_fd) {
        handle_connection();
      } else {
        if (events[i].events & (EPOLLRDHUP | EPOLLHUP | EPOLLERR)) {
          Connection* conn = static_cast<Connection*>(events[i].data.ptr);
          close(conn->socket_fd);
          pool.release(conn);
        } else if (events[i].events & EPOLLIN) {
          handle_read_event(static_cast<Connection*>(events[i].data.ptr));
        } else if (events[i].events & EPOLLOUT) {
          handle_write_event(static_cast<Connection*>(events[i].data.ptr), response);
        }
      }
    }
  }
}
