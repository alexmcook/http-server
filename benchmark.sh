#!/bin/bash
taskset -c 4-7 wrk -t4 -c1024 -d3s -s payload.lua http://127.0.0.1:8080
