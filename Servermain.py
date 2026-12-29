
import socket

HOST = "127.0.0.1"
PORT = 5003

s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)

# Allow address reuse
s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)

try:
    s.bind((HOST, PORT))

    s.listen(5)

    print(f"Server running at {HOST}:{PORT}")

    while True:
        conn, addr = s.accept()

        print("Client connected:", addr)

        with conn:
            conn.sendall(b"Hello from Python Server!")

except OSError as e:
    print("Socket error:", e)

finally:
    s.close()
