#!/bin/bash
taskset -c 1,3,5,7-19 wrk -t4 -c1024 -d3s -s payload.lua http://127.0.0.1:8080
