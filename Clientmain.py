
import socket

HOST = "127.0.0.1"
PORT = 5003

client = socket.socket(socket.AF_INET, socket.SOCK_STREAM)

try:
    client.connect((HOST, PORT))

    print(f"Connected to {HOST}:{PORT}")

    while True:
        message = input("Message (exit to quit): ")

        if message.lower() == "exit":
            break

        client.sendall(message.encode("utf-8"))

        response = client.recv(4096)

        if not response:
            print("Server disconnected")
            break

        print("Server:", response.decode("utf-8"))

except ConnectionRefusedError:
    print("Server is not running!")

except OSError as e:
    print("Socket error:", e)

finally:
    client.close()
    print("Client closed")
