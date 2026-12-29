
import socket

HOST = "127.0.0.1"
PORT = 5002

server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)

try:
    server.bind((HOST, PORT))
    server.listen(5)

    print(f"Server listening on {HOST}:{PORT}")

    while True:
        conn, addr = server.accept()

        with conn:
            print("Client connected:", addr)

            conn.sendall(b"Welcome to Python Server!")

            while True:
                data = conn.recv(4096)

                if not data:
                    break

                message = data.decode("utf-8")
                print("Client:", message)

                response = f"Server received: {message}"
                conn.sendall(response.encode("utf-8"))

            print("Client disconnected")

except OSError as e:
    print("Server error:", e)

finally:
    server.close()
