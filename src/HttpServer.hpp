#pragma once

#include <iostream>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/epoll.h>
#include "ConnectionPool.hpp"

class HttpServer {
private:
  bool set_non_blocking(int fd);
  int server_fd{-1};
  int epoll_fd{-1};
  sockaddr_in server_addr{};
  epoll_event events[64]{};
  ConnectionPool pool{1024};

public:
  HttpServer();
  void init();
};
