#ifndef INDEX_H
#define INDEX_H
#include <Arduino.h>

// This stores our entire HTML/JS web page in the ESP32's program memory!
const char* htmlHomePage PROGMEM = R"HTML(
<!DOCTYPE html>
<html>
<head>
  <title>ESP32 3D Digital Twin</title>
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <style>
    body { margin: 0; overflow: hidden; background-color: #1a1a2e; color: #e94560; font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif; }
    #dashboard { position: absolute; top: 20px; left: 20px; z-index: 100; background: rgba(0,0,0,0.7); padding: 20px; border-radius: 10px; border: 1px solid #e94560; }
    h2 { margin: 0 0 10px 0; font-size: 24px; color: #fff; }
    p { margin: 5px 0; color: #aaa; font-size: 16px; }
    #status { font-weight: bold; color: #f9a826; }
  </style>
  <!-- Import the Three.js 3D Engine -->
  <script src="https://cdnjs.cloudflare.com/ajax/libs/three.js/r128/three.min.js"></script>
</head>
<body>
  <div id="dashboard">
    <h2>IMU Digital Twin 🚀</h2>
    <p>Connection: <span id="status">Waiting for ESP32...</span></p>
  </div>

  <script>
    // 1. Setup the 3D Scene
    const scene = new THREE.Scene();
    const camera = new THREE.PerspectiveCamera(75, window.innerWidth / window.innerHeight, 0.1, 1000);
    const renderer = new THREE.WebGLRenderer({ antialias: true, alpha: true });
    renderer.setSize(window.innerWidth, window.innerHeight);
    document.body.appendChild(renderer.domElement);

    // 2. Add Lighting
    const ambientLight = new THREE.AmbientLight(0xffffff, 0.6);
    scene.add(ambientLight);
    const dirLight = new THREE.DirectionalLight(0xffffff, 0.8);
    dirLight.position.set(10, 20, 10);
    scene.add(dirLight);

    // 3. Create the 3D Sensor Object (A Box with colored faces)
    const geometry = new THREE.BoxGeometry(4, 0.5, 2.5);
    const materials = [
      new THREE.MeshLambertMaterial({color: 0xff3333}), // Right - Red
      new THREE.MeshLambertMaterial({color: 0x33ff33}), // Left - Green
      new THREE.MeshLambertMaterial({color: 0x3333ff}), // Top - Blue
      new THREE.MeshLambertMaterial({color: 0xffff33}), // Bottom - Yellow
      new THREE.MeshLambertMaterial({color: 0x33ffff}), // Front - Cyan
      new THREE.MeshLambertMaterial({color: 0xff33ff})  // Back - Magenta
    ];
    const sensorBox = new THREE.Mesh(geometry, materials);
    scene.add(sensorBox);

    camera.position.z = 5;
    camera.position.y = 3;
    camera.lookAt(0,0,0);

    // ==========================================
    // THE FIX: SMOOTHING (SLERP)
    // ==========================================
    // We create a "target" rotation. The WebSocket updates the target, 
    // and the animation loop smoothly glides the box towards it.
    const targetQuaternion = new THREE.Quaternion();

    // 4. Animation Loop
    function animate() {
      requestAnimationFrame(animate);
      
      // Spherical Linear Interpolation (slerp). 
      // The '0.15' is the glide speed. Lower is smoother, higher is more rigid.
      sensorBox.quaternion.slerp(targetQuaternion, 0.15); 
      
      renderer.render(scene, camera);
    }
    animate();

    // 5. Connect to ESP32 via WebSockets
    const gateway = `ws://${window.location.hostname}/ws`;
    let websocket;
    
    function initWebSocket() {
      websocket = new WebSocket(gateway);
      
      websocket.onopen = () => { document.getElementById('status').innerText = 'Live 🟢'; document.getElementById('status').style.color = '#33ff33'; };
      
      websocket.onclose = () => { document.getElementById('status').innerText = 'Disconnected 🔴'; document.getElementById('status').style.color = '#ff3333'; setTimeout(initWebSocket, 2000); };
      
      // When we receive new sensor data from the ESP32
      websocket.onmessage = (event) => {
        // We expect a string like: "qx,qy,qz,qw"
        const data = event.data.split(',');
        if(data.length === 4) {
          const qx = parseFloat(data[0]);
          const qy = parseFloat(data[1]);
          const qz = parseFloat(data[2]);
          const qw = parseFloat(data[3]);
          
          // Update the TARGET destination, not the immediate box position
          targetQuaternion.set(qx, qz, qy, qw);
        }
      };
    }
    initWebSocket();

    // Keep it responsive if the window resizes
    window.addEventListener('resize', () => {
      camera.aspect = window.innerWidth / window.innerHeight;
      camera.updateProjectionMatrix();
      renderer.setSize(window.innerWidth, window.innerHeight);
    });
  </script>
</body>
</html>
)HTML";

#endif