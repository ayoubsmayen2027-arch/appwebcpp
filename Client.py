
import socket

HOST = "127.0.0.1"
PORT = 5004

client = socket.socket(socket.AF_INET, socket.SOCK_STREAM)

try:
    client.connect((HOST, PORT))

    print(client.recv(4096).decode())

    while True:
        message = input("You: ")

        if message.lower() == "exit":
            break

        client.sendall(message.encode("utf-8"))

        response = client.recv(4096)

        if not response:
            print("Server disconnected")
            break

        print("Server:", response.decode())

except OSError as e:
    print("Connection error:", e)

finally:
    client.close()
