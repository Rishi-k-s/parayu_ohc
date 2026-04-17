import socket
import struct

HOST = "172.20.124.32"   # Listen on all interfaces (better than fixed IP)
PORT = 5000

def recv_exact(sock, size):
    data = b''
    while len(data) < size:
        packet = sock.recv(size - len(data))
        if not packet:
            return None
        data += packet
    return data

# Create socket
s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
s.bind((HOST, PORT))
s.listen(1)

print(f"Listening on {HOST}:{PORT}")

conn, addr = s.accept()
print("Connected:", addr)

try:
    # Disable buffering for real-time writing
    with open("audio.raw", "wb", buffering=0) as f:
        print("Receiving audio...")

        while True:
            # Read packet size (2 bytes)
            header = recv_exact(conn, 2)
            if not header:
                print("Connection closed by client")
                break

            packet_size = struct.unpack('<H', header)[0]

            # Read audio data
            audio = recv_exact(conn, packet_size)
            if not audio:
                print("Audio stream ended")
                break

            # Write immediately
            f.write(audio)

            # Debug (optional but useful)
            print(f"Received packet: {packet_size} bytes")

except KeyboardInterrupt:
    print("\nStopping server...")

finally:
    conn.close()
    s.close()
    print("Server closed")