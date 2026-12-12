# Network regression checks

Build and run `t_network_regression` and `t_connection_lifecycle` in Ubuntu.
Run `python3 src/tester/run_coroutine_regression.py <build-directory>` after
building `stress_client_test` and `stress_server_test` for the end-to-end check.

The network test injects one partial write followed by EAGAIN, then uses a real
TCP socket and epoll loop to verify delivery and removal of writable interest.
The lifecycle test checks HTTP/Rapid heartbeat replies, reconnect recovery,
release of pending heartbeat requests, and destruction before timer deadlines.

Rapid heartbeat wire format now uses version 1, command 255 and an empty body.
Version 0, command 255 with an empty body is an ordinary business message.
Upgrade clients and servers together: legacy version 0 heartbeat packets are
no longer classified as heartbeats by the new decoder.
