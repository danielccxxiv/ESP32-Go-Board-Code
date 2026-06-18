import serial
import subprocess
import time

# ===== CONFIGURATION =====
SERIAL_PORT = '/dev/ttyUSB0'  # check with: ls /dev/tty*
BAUD_RATE = 115200
GTP_ENGINE = 'gnugo'
GTP_ARGS = ['--mode', 'gtp']
BOARD_SIZE = 19

# ===== SERIAL CONNECTION =====
ser = serial.Serial(SERIAL_PORT, BAUD_RATE, timeout=1)
time.sleep(2)

# ===== GTP ENGINE =====
engine = subprocess.Popen(
    [GTP_ENGINE] + GTP_ARGS,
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

def send_to_esp(msg):
    print(f"[ESP →] {msg}")
    ser.write((msg + '\n').encode())
    ser.flush()

def read_from_esp():
    line = ser.readline().decode('utf-8', errors='ignore').strip()
    if line:
        print(f"[ESP ←] {line}")
    return line

# ===== INITIALIZE ENGINE =====
gtp_send(f'boardsize {BOARD_SIZE}')
gtp_send('clear_board')
gtp_send('komi 6.5')

print("\nGo board bridge started.")
print("Phone plays as Black (Player 1 - Red).")
print("Engine plays as White (Player 2 - Green).")
print("Press Ctrl+C to quit.\n")

# ===== GAME LOOP =====
current_color = 'black'

while True:
    try:
        if current_color == 'black':
            # Wait for human move from ESP32
            print("Waiting for phone move (Black)...")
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
            # Engine generates a move
            response = gtp_send('genmove white')
            parts = response.split()
            if len(parts) < 2:
                print("Unexpected engine response, exiting.")
                break

            move = parts[1].upper()

            if move == 'RESIGN':
                print("Engine resigns. Phone wins!")
                send_to_esp("RESIGN")
                break
            elif move == 'PASS':
                print("Engine passes.")
                send_to_esp("-")
            else:
                send_to_esp(move)

            # Wait for ESP32 to confirm engine move accepted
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
ser.close()
print("Bridge closed.")
