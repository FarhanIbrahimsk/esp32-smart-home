# Smart Home System (ESP32 + MQTT)

Phone controls 12V loads over Wi-Fi. One ESP32 per node, Mosquitto on a laptop as the hub.

```
phone (MQTT app) --Wi-Fi--> laptop: Mosquitto :1883 <--Wi-Fi-- ESP32 nodes (led, fan, sensor, relay)
```

## Layout
- `node_template/` - the one sketch every node starts from. Edit only the "YOUR NODE" block.
- `led_dimmer/led_dimmer_section.txt` - LED dimmer node; pastes over that block (on the `test` branch until verified on hardware).
- `hub/mosquitto.conf` - broker config.

## Network (read this first)
VCU Wi-Fi won't work: it's WPA2-Enterprise (ESP32 can't easily join) and blocks device-to-device traffic.
Use a hotspot. ESP32 is **2.4 GHz only**.
- **Laptop hotspot (group sessions):** Settings > Network > Mobile hotspot > Network band **2.4 GHz**.
  Laptop IP is always `192.168.137.1`.
- **Phone hotspot (testing at home):** Android: Hotspot > AP band > 2.4 GHz. iPhone: turn on Maximize Compatibility.
  Connect the laptop to it too, run `ipconfig`, and use the IPv4 under "Wireless LAN adapter Wi-Fi" as `MQTT_HOST`.
  This IP can change when the hotspot reconnects.
- ESP32, laptop, and the phone running the dashboard must all be on the same hotspot.

## Hub setup (laptop, Windows)
One-time:
1. Install Mosquitto (mosquitto.org/download, Windows 64-bit installer).
2. Stop the built-in service (it only listens on localhost and blocks port 1883). In an **admin** Command Prompt:
   ```
   net stop mosquitto
   sc config mosquitto start= demand
   ```
   (PowerShell equivalent of the 2nd line: `Set-Service mosquitto -StartupType Manual`.)
3. Firewall, admin Command Prompt:
   ```
   netsh advfirewall firewall add rule name="Mosquitto MQTT" dir=in action=allow protocol=TCP localport=1883 profile=private
   ```
   If Windows pops up a firewall prompt the first time Mosquitto runs, click **Allow**.

Every session: start the broker and **leave the window open** (it is the hub; closing it stops everything):
```
"C:\Program Files\mosquitto\mosquitto.exe" -c "<path to>\hub\mosquitto.conf" -v
```
Expect `Opening ipv4 listen socket on port 1883`. Each device that connects shows `New client connected ...`.

Test from two more windows:
```
"C:\Program Files\mosquitto\mosquitto_sub.exe" -h localhost -t "home/#" -v
"C:\Program Files\mosquitto\mosquitto_pub.exe" -h localhost -t home/led/set -m TOGGLE
```

## Node setup (each person, Arduino IDE)
1. Boards Manager > **esp32 by Espressif** (3.x). Library Manager > **PubSubClient**. Tools > Board > **ESP32 Dev Module**, Tools > Port > the board's COM port.
2. Keep the folder named `node_template` (must match `node_template.ino`). Open the `.ino`; files show as tabs.
3. Make `secrets.h` **inside the IDE**: tab-bar menu (or Ctrl+Shift+N) > New Tab > `secrets.h`, paste in `secrets.example.h`, fill in hotspot name/password and `MQTT_HOST`.
   (Renaming in File Explorer with hidden extensions can create `secrets.h.h`.)
4. Set `NODE_ID` ("led", "fan", "sensor", "relay"). Upload. If it stalls at `Connecting....`, hold BOOT.
5. Serial Monitor at 115200. Expect `Wi-Fi: connecting ...` then `MQTT: connected`.
6. Use a USB-A to USB-C cable (some boards won't power up on C-to-C).

## Phone dashboard
IoT MQTT Panel (Android) or an iOS equivalent. Broker = laptop IP, port 1883, TCP, no login.
Switch panel for a node (example: led):
- Topic (publish): `home/led/set` - **full path**, lowercase, no leading `/`
- Subscribe topic: `home/led/state`
- Payload on `ON`, payload off `OFF` (exact caps). Retain off, QoS 0.
Slider 0-255 (dimmer): publish to `home/led/set`.

## Topics
| Topic | Direction | Meaning |
|---|---|---|
| `home/<node>/set` | to node | commands |
| `home/<node>/state` | from node | current state (retained) |
| `home/<node>/status` | from node | `online` / `offline` (automatic) |
| `home/<node>/ping` -> `pong` | both | latency measurement |

## Troubleshooting
| Symptom | Cause / fix |
|---|---|
| Serial stuck on `Wi-Fi: connecting` | Hotspot is 5 GHz or wrong password. |
| `MQTT: failed, rc=-2` | Can't reach the hub. 1) Is the broker window still open? 2) Is `MQTT_HOST` the laptop's IP on *this* network? 3) Firewall (check for a Block rule on mosquitto.exe). |
| Broker: `Only one usage of each socket address` | Mosquitto service still running. `net stop mosquitto` (admin). |
| `net stop` says Access is denied | Terminal isn't admin. Win+X > Terminal (Admin). |
| `Set-Service` not recognized | You're in Command Prompt, not PowerShell. Use `sc config mosquitto start= demand`. |
| Command sent, nothing happens | Topic doesn't match `NODE_ID`. Check `home/<node>/set` and watch the broker window: it logs every topic it receives. |
| Phone switch does nothing | Broker window shows the topic the phone used. Must be the full `home/<node>/set`, not just `led`. |

## Measured numbers (resume)
Latency: publish to `home/<id>/ping`, time until `home/<id>/pong` comes back. Script to log this: TODO.
