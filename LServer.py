
import socket
import threading

HOST = "127.0.0.1"
PORT = 5003

stop_event = threading.Event()

server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)

def handle_client(conn, addr):
    print("Client connected:", addr)

    try:
        with conn:
            conn.sendall(b"Welcome to Python Server!")

            while not stop_event.is_set():
                data = conn.recv(4096)

                if not data:
                    break

                message = data.decode("utf-8")
                print("Client:", message)

                response = f"Received: {message}"
                conn.sendall(response.encode("utf-8"))

    except OSError as e:
        if not stop_event.is_set():
            print("Client error:", e)

    print("Client disconnected:", addr)


def run_server():
    try:
        server.bind((HOST, PORT))
        server.listen(5)

        # Prevent accept() from blocking forever.
        server.settimeout(1.0)

        print(f"Server running on {HOST}:{PORT}")

        while not stop_event.is_set():

            try:
                conn, addr = server.accept()

                if stop_event.is_set():
                    conn.close()
                    break

                threading.Thread(
                    target=handle_client,
                    args=(conn, addr),
                    daemon=True
                ).start()

            except socket.timeout:
                continue

            except OSError as e:
                if not stop_event.is_set():
                    print("Accept error:", e)
                break

    except OSError as e:
        print("Server error:", e)

    finally:
        server.close()
        print("Server stopped.")


if __name__ == "__main__":
    try:
        run_server()

    except KeyboardInterrupt:
        print("\nStopping server...")
        stop_event.set()
