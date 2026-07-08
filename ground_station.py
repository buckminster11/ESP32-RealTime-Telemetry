import socket
from vpython import *

# --- 1. Network Setup ---
UDP_IP = "0.0.0.0"
UDP_PORT = 5000

sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.bind((UDP_IP, UDP_PORT))
# CRUCIAL: Set the socket to non-blocking so the 3D scene doesn't freeze waiting for packets
sock.setblocking(False) 

print(f"Listening for telemetry on port {UDP_PORT}...")
print("Look for the VPython browser window to open!")

# --- 2. 3D Scene Setup ---
# This creates a local web server and opens a 3D canvas in your default browser
scene = canvas(title="ESP32 BNO085 Digital Twin", width=800, height=600)
scene.background = color.gray(0.1)

# Create the individual airplane parts
fuselage = cylinder(pos=vector(-2.5, 0, 0), axis=vector(5, 0, 0), radius=0.4, color=color.white)
main_wing = box(pos=vector(0.5, 0, 0), length=1.5, width=5, height=0.1, color=color.white)
tail_wing = box(pos=vector(-2, 0, 0), length=0.8, width=2, height=0.1, color=color.white)
tail_fin = box(pos=vector(-2, 0.4, 0), length=0.8, width=0.1, height=0.8, color=color.red)

# Glue the parts together into a single controllable 3D object
airplane = compound([fuselage, main_wing, tail_wing, tail_fin])

# Add static axes to the background for visual reference (X=Red, Y=Green, Z=Blue)
arrow(pos=vector(0,0,0), axis=vector(2,0,0), color=color.red, shaftwidth=0.05)
arrow(pos=vector(0,0,0), axis=vector(0,2,0), color=color.green, shaftwidth=0.05)
arrow(pos=vector(0,0,0), axis=vector(0,0,2), color=color.blue, shaftwidth=0.05)

# --- 3. Main Telemetry Loop ---
while True:
    # Lock the framerate to 100Hz to perfectly match the ESP32's output
    rate(100) 
    
    latest_data = None
    
    # 1. THE BUFFER DRAIN: Rapidly read all packets until the buffer is empty
    try:
        while True:
            data, addr = sock.recvfrom(1024)
            latest_data = data # Constantly overwrite with the newest packet
    except BlockingIOError:
        # This triggers when the waiting room is finally empty.
        pass 
    
    # 2. Render only if we actually grabbed fresh data this frame
    if latest_data is not None:
        try:
            raw_string = latest_data.decode('utf-8')
            parts = raw_string.split(',')
            
            if len(parts) == 4:
                raw_qx = float(parts[0])
                raw_qy = float(parts[1])
                raw_qz = float(parts[2])
                raw_qw = float(parts[3])
                
                # --- AXIS REMAPPING ZONE ---
                qx = raw_qx
                qy = raw_qz  
                qz = -raw_qy 
                qw = raw_qw
                
                # --- The Math: Quaternion to Direction Vectors ---
                vx = 1.0 - 2.0*(qy**2 + qz**2)
                vy = 2.0*(qx*qy + qw*qz)
                vz = 2.0*(qx*qz - qw*qy)
                
                ux = 2.0*(qx*qy - qw*qz)
                uy = 1.0 - 2.0*(qx**2 + qz**2)
                uz = 2.0*(qy*qz + qw*qx)
                
                # Apply the computed vectors directly to the 3D airplane
                airplane.axis = vector(vx, vy, vz)
                airplane.up = vector(ux, uy, uz)
                
        except Exception as e:
            print(f"Data error: {e}")