#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <format>
#include <iostream>
#include <fcntl.h>
#include <sys/epoll.h>

bool set_non_blocking(int fd) {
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
}

int main() {
  int server_fd = socket(AF_INET, SOCK_STREAM, 0);
  if (server_fd < 0) {
    std::cerr << "Socket creation failed" << std::endl;
    return 1;
  }

  set_non_blocking(server_fd);

  struct sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = INADDR_ANY;
  addr.sin_port = htons(8080);
  socklen_t addr_len = sizeof(addr);

  int opt = 1;
  if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
    std::cerr << "Set socket options failed" << std::endl;
    close(server_fd);
    return 1;
  }

  if (bind(server_fd, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0) {
    std::cerr << "Bind failed" << std::endl;
    close(server_fd);
    return 1;
  }

  if (listen(server_fd, SOMAXCONN) < 0) {
    std::cerr << "Listen failed" << std::endl;
    close(server_fd);
    return 1;
  }

  int epoll_fd  = epoll_create1(0);
  if (epoll_fd < 0) {
    std::cerr << "Epoll creation failed" << std::endl;
    close(server_fd);
    return 1;
  }

  struct epoll_event event{};
  event.events = EPOLLIN;
  event.data.fd = server_fd;
  if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, server_fd, &event) < 0) {
    std::cerr << "Epoll ctl failed" << std::endl;
    close(server_fd);
    close(epoll_fd);
    return 1;
  }

  int n = 0;
  while (true) {
    // Wait for activity
    int num_fds = epoll_wait(epoll_fd, &event, 1, -1);

    for (int i = 0; i < num_fds; ++i) {
      if (event.data.fd == server_fd) {
        sockaddr_in addr{};
        socklen_t addr_len = sizeof(addr);

        int client_fd = accept(server_fd, reinterpret_cast<struct sockaddr*>(&addr), &addr_len);
        if (client_fd < 0) {
          std::cerr << "Accept failed" << std::endl;
          continue;
        }

        const char* response = "HTTP/1.1 200 OK\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
        int err = send(client_fd, response, strlen(response), MSG_NOSIGNAL);
        if (err < 0) {
          std::cerr << "Send failed" << std::endl;
        } else {
          // std::cout << "Response sent to client: " << response << std::endl;
        }
        close(client_fd);
      } else {
        // Handle other events
      }
    }

  }

  return 0;
}
