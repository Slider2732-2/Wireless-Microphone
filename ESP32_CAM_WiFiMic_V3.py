
import socket
import wave
import time

# -----------------------------
# Settings
# -----------------------------

UDP_IP = "0.0.0.0"
UDP_PORT = 12345

ESP32_HEARTBEAT_PORT = 12346

SAMPLE_RATE = 44100
CHANNELS = 2
SAMPLE_WIDTH = 2

PACKET_SIZE = 1280

FILENAME = "INMP441_44100.wav"

# -----------------------------
# UDP receiver
# -----------------------------

sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.bind((UDP_IP, UDP_PORT))

print("INMP441 WAV recorder")
print("--------------------")
print(f"Listening on UDP port {UDP_PORT}")
print("Waiting for audio...")

# -----------------------------
# WAV file
# -----------------------------

wav_file = wave.open(FILENAME, "wb")

wav_file.setnchannels(CHANNELS)
wav_file.setsampwidth(SAMPLE_WIDTH)
wav_file.setframerate(SAMPLE_RATE)

packets = 0
bytes_received = 0
start_time = time.time()

last_heartbeat = 0

print(f"Recording to {FILENAME}")
print("PC heartbeat enabled")
print("Press CTRL+C to stop recording.")
print()

try:

    while True:

        data, addr = sock.recvfrom(4096)

        if len(data) != PACKET_SIZE:
            print(f"Unexpected packet size: {len(data)}")
            continue

        # Write audio to WAV file
        wav_file.writeframesraw(data)

        packets += 1
        bytes_received += len(data)

        # -----------------------------
        # Send heartbeat to ESP32
        # -----------------------------

        now = time.monotonic()

        if now - last_heartbeat >= 1.0:

            sock.sendto(
                b"PC_OK",
                (addr[0], ESP32_HEARTBEAT_PORT)
            )

            last_heartbeat = now

        # -----------------------------
        # Report every 50 packets
        # -----------------------------

        if packets % 50 == 0:

            elapsed = time.time() - start_time

            print(
                f"Packets: {packets}  "
                f"Received: {bytes_received / 1024:.1f} KB  "
                f"Time: {elapsed:.1f}s"
            )

except KeyboardInterrupt:
    print("\nStopping recording...")

finally:

    wav_file.close()
    sock.close()

    elapsed = time.time() - start_time

    print()
    print("Recording finished.")
    print(f"Packets received: {packets}")
    print(f"Recording time: {elapsed:.1f} seconds")
    print(f"File saved: {FILENAME}")

