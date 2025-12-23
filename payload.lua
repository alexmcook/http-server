local size = 1024 * 64
local data = string.rep("a", size)

wrk.method = "POST"
wrk.body = data
wrk.headers["Content-Type"] = "text/plain"
