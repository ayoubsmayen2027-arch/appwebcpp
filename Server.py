
import socket
import threading
import queue

HOST = "127.0.0.1"
PORT = 5004

stop_event = threading.Event()
log_queue = queue.Queue()

server_socket = None
clients = {}
clients_lock = threading.Lock()


def log(message):
    log_queue.put(message)


def handle_client(conn, addr):
    log(f"[+] Client connected: {addr}")

    with clients_lock:
        clients[addr] = conn

    try:
        conn.settimeout(1.0)
        conn.sendall(b"Welcome to Python TCP Server!\n")

        while not stop_event.is_set():
            try:
                data = conn.recv(4096)

                if not data:
                    break

                message = data.decode("utf-8", errors="replace").strip()

                log(f"[CLIENT {addr}] {message}")

                response = f"Server received: {message}\n"
                conn.sendall(response.encode("utf-8"))

            except socket.timeout:
                continue

            except OSError:
                break

    finally:
        with clients_lock:
            clients.pop(addr, None)

        conn.close()
        log(f"[-] Client disconnected: {addr}")


def run_server():
    global server_socket

    try:
        server_socket = socket.socket(
            socket.AF_INET,
            socket.SOCK_STREAM
        )

        server_socket.setsockopt(
            socket.SOL_SOCKET,
            socket.SO_REUSEADDR,
            1
        )

        server_socket.bind((HOST, PORT))
        server_socket.listen(10)
        server_socket.settimeout(1.0)

        log(f"Server listening on {HOST}:{PORT}")

        while not stop_event.is_set():

            try:
                conn, addr = server_socket.accept()

                if stop_event.is_set():
                    conn.close()
                    break

                thread = threading.Thread(
                    target=handle_client,
                    args=(conn, addr),
                    daemon=True
                )

                thread.start()

            except socket.timeout:
                continue

            except OSError as e:
                if not stop_event.is_set():
                    log(f"Accept error: {e}")
                break

    except OSError as e:
        log(f"Server error: {e}")

    finally:
        stop_server()
        log("Server stopped.")


def start_server():
    global server_thread

    if 'server_thread' in globals() and server_thread.is_alive():
        log("Server already running.")
        return

    stop_event.clear()

    server_thread = threading.Thread(
        target=run_server,
        daemon=True
    )

    server_thread.start()


def stop_server():
    stop_event.set()

    # Close connected clients
    with clients_lock:
        current_clients = list(clients.values())

    for conn in current_clients:
        try:
            conn.shutdown(socket.SHUT_RDWR)
        except OSError:
            pass

        try:
            conn.close()
        except OSError:
            pass

    log("Stopping server...")


if __name__ == "__main__":
    try:
        start_server()

        while True:
            command = input("Command (start/stop/exit): ").strip().lower()

            if command == "start":
                start_server()

            elif command == "stop":
                stop_server()
                break

            elif command == "exit":
                stop_server()
                break

    except KeyboardInterrupt:
        stop_server()

    finally:
        if 'server_thread' in globals():
            server_thread.join(timeout=3)
