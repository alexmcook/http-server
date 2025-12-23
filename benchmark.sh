#!/bin/bash
taskset -c 4-7 wrk -t4 -c100 -d5s http://127.0.0.1:8080
