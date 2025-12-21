#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <format>
#include <iostream>

int main() {
  int server_fd = socket(AF_INET, SOCK_STREAM, 0);
  if (server_fd < 0) {
    std::cerr << "Socket creation failed" << std::endl;
    return 1;
  }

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

  if (listen(server_fd, 3) < 0) {
    std::cerr << "Listen failed" << std::endl;
    close(server_fd);
    return 1;
  }

  int n = 0;
  while (true) {
    int client_fd = accept(server_fd, reinterpret_cast<struct sockaddr*>(&addr), &addr_len);
    if (client_fd < 0) {
      std::cerr << "Accept failed" << std::endl;
      continue;
    }

    std::string body = std::format("Hello, World {}", n);
    std::string response = std::format("HTTP/1.1 200 OK\r\nContent-Length: {}\r\n\r\n{}", body.length(), body);
    int err = send(client_fd, response.c_str(), response.length(), 0);
    if (err < 0) {
      std::cerr << "Send failed" << std::endl;
    } else {
      std::cout << "Response sent to client: " << response << std::endl;
    }
    ++n;
    close(client_fd);
  }

  return 0;
}
