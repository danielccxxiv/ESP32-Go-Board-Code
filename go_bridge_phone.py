import subprocess
import time
import socket

# ===== CONFIGURATION =====
ESP32_MAC = 'E0:8C:FE:C1:1A:12'
BOARD_SIZE = 19

# ===== BLUETOOTH CONNECTION =====
bt_socket = socket.socket(socket.AF_BLUETOOTH, socket.SOCK_STREAM, socket.BTPROTO_RFCOMM)
bt_socket.connect((ESP32_MAC, 1))
print("Connected to ESP32 via Bluetooth")

def send_to_esp(msg):
    print(f"[ESP →] {msg}")
    bt_socket.send((msg + '\n').encode())

def read_from_esp():
    data = b''
    while True:
        char = bt_socket.recv(1)
        if char == b'\n':
            break
        data += char
    line = data.decode('utf-8', errors='ignore').strip()
    if line:
        print(f"[ESP ←] {line}")
    return line

# ===== GTP ENGINE =====
engine = subprocess.Popen(
    ['gnugo', '--mode', 'gtp'],
    stdin=subprocess.PIPE,
    stdout=subprocess.PIPE,
    stderr=subprocess.PIPE,
    text=True
)

time.sleep(1)
print("Engine return code:", engine.poll())

def gtp_send(cmd):
    print(f"[GTP →] {cmd}")
    try:
        engine.stdin.write(cmd + '\n')
        engine.stdin.flush()
    except BrokenPipeError:
        err = engine.stderr.read()
        print("Engine crashed. stderr:", err)
        return ''

    response = ''
    while True:
        line = engine.stdout.readline()
        if not line:
            break
        response += line
        if response.strip().startswith('=') and line.strip() == '':
            break

    print(f"[GTP ←] {response.strip()}")
    return response.strip()

# ===== INITIALIZE ENGINE =====
gtp_send(f'boardsize {BOARD_SIZE}')
gtp_send('clear_board')
gtp_send('komi 6.5')

print("\nBridge started. Phone engine vs ESP32 human.")
print("Engine plays White. Human plays Black via ESP32.\n")

# ===== GAME LOOP =====
current_color = 'black'

while True:
    try:
        if current_color == 'black':
            print("Waiting for human move (Black)...")
            move = ''
            while not move:
                line = read_from_esp()
                if 'played at' in line.lower():
                    parts = line.split('at')
                    if len(parts) > 1:
                        move = parts[1].strip().upper()
                        if move == 'PASS' or move == '-':
                            move = 'PASS'

            if move == 'PASS':
                gtp_send('play black pass')
            else:
                gtp_send(f'play black {move}')

            current_color = 'white'

        else:
            response = gtp_send('genmove white')
            parts = response.split()
            if len(parts) < 2:
                print("Unexpected engine response, exiting.")
                break

            move = parts[1].upper()

            if move == 'RESIGN':
                print("Engine resigns. Human wins!")
                send_to_esp("RESIGN")
                break
            elif move == 'PASS':
                print("Engine passes.")
                send_to_esp("-")
            else:
                send_to_esp(move)

            while True:
                line = read_from_esp()
                if 'engine_move_accepted' in line.lower():
                    break
                if 'game over' in line.lower():
                    break

            current_color = 'black'

    except KeyboardInterrupt:
        print("\nQuitting.")
        break

# ===== CLEANUP =====
gtp_send('quit')
engine.terminate()
bt_socket.close()
print("Bridge closed.")
