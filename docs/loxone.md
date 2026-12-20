# Loxone integration

Grilly supports two integration paths. Grilly cannot be switched on over the network. When off, HTTP returns nothing; `online=0` indicates shutdown. MQTT Last Will reports an unexpected disconnection as `status=offline`.

## Way A: LoxBerry MQTT Gateway

Configure the MQTT broker in Settings. Subscribe the LoxBerry MQTT Gateway to `grilly-plus/<uuid>/state/#` and `grilly-plus/<uuid>/status`. Each retained state topic contains one plain value. Map, for example, `state/probe/1/temp` to an analog virtual input and `state/probe/1/connected` to a digital input. Flat changes are checked every second, with a five-minute heartbeat. `mqtt_json` (default true) controls the full `/grill` JSON at the configured interval; probes and settings remain available.

Publish plain values to `grilly-plus/<uuid>/cmd/`: `mute` (any nonempty payload), `probe/N/mute` (any), `probe/N/target` (number, 0 clears target), or `power_off` (`1`). Commands clear the concrete retained topic after processing; avoid retained commands because replay after reconnect can repeat an action. Invalid commands report on `/error`.

## Way B: direct Miniserver

Create a virtual HTTP input at `http://<grill>/api/loxone`, polling every 10 seconds. Add command recognition `p1_temp=\v` for probe 1 temperature. The response is plain text, one `key=value` per line, without authentication.

For push updates, set Loxone host to the Miniserver IP and UDP port to 7000. Create a virtual UDP input listening on port 7000, with command recognition `p1_temp=\v`. Datagrams contain semicolon-separated values and stay below 1400 bytes. A full heartbeat is sent every minute. Empty host disables UDP.

Import the XML templates in [loxone/](loxone/) and replace 192.168.1.50 with the grill IP. Configure virtual outputs using POST:

| Path | JSON body |
| --- | --- |
| `/api/alarm/mute` | `{}` |
| `/api/probes/{N}/alarm/mute` | `{}` |
| `/api/probes` | `[{"probe_id":1,"target_temperature":<v>}]` |
| `/api/power/off` | `{}` |

Use `Content-Type: application/json`. Power off requires Basic authentication `admin:<password>` when an admin password is configured. Configure Basic authentication on virtual outputs as needed. Muting and existing probe updates follow their existing API permissions.

## Keys

Numbers use a decimal point; booleans are 0/1. Temperatures and targets use the configured unit, with one decimal place. Disconnected probes omit temperature. Target 0 means no target; ETA -1 means unknown. Auto-off -1 means inactive; off drain -1 means unavailable. `off_hours` has one decimal place; `off_reason` is a short string. Temperature changes require 0.5 degrees since the last emitted value; ETA changes require one minute.

| MQTT state key | Loxone key |
| --- | --- |
| `battery` | `battery` |
| `charging` | `charging` |
| `alarm` | `alarm` |
| `auto_off_in` | `auto_off_in` |
| `off_drain_ua` | `off_drain_ua` |
| `off_hours` | `off_hours` |
| `off_reason` | `off_reason` |
| `online` | `online` |
| `probe/1/temp` | `p1_temp` |
| `probe/1/connected` | `p1_conn` |
| `probe/1/target` | `p1_target` |
| `probe/1/eta_min` | `p1_eta` |
| `probe/1/alarm` | `p1_alarm` |
| `probe/2/temp` | `p2_temp` |
| `probe/2/connected` | `p2_conn` |
| `probe/2/target` | `p2_target` |
| `probe/2/eta_min` | `p2_eta` |
| `probe/2/alarm` | `p2_alarm` |
| `probe/3/temp` | `p3_temp` |
| `probe/3/connected` | `p3_conn` |
| `probe/3/target` | `p3_target` |
| `probe/3/eta_min` | `p3_eta` |
| `probe/3/alarm` | `p3_alarm` |
| `probe/4/temp` | `p4_temp` |
| `probe/4/connected` | `p4_conn` |
| `probe/4/target` | `p4_target` |
| `probe/4/eta_min` | `p4_eta` |
| `probe/4/alarm` | `p4_alarm` |
| `probe/5/temp` | `p5_temp` |
| `probe/5/connected` | `p5_conn` |
| `probe/5/target` | `p5_target` |
| `probe/5/eta_min` | `p5_eta` |
| `probe/5/alarm` | `p5_alarm` |
| `probe/6/temp` | `p6_temp` |
| `probe/6/connected` | `p6_conn` |
| `probe/6/target` | `p6_target` |
| `probe/6/eta_min` | `p6_eta` |
| `probe/6/alarm` | `p6_alarm` |
| `probe/7/temp` | `p7_temp` |
| `probe/7/connected` | `p7_conn` |
| `probe/7/target` | `p7_target` |
| `probe/7/eta_min` | `p7_eta` |
| `probe/7/alarm` | `p7_alarm` |
| `probe/8/temp` | `p8_temp` |
| `probe/8/connected` | `p8_conn` |
| `probe/8/target` | `p8_target` |
| `probe/8/eta_min` | `p8_eta` |
| `probe/8/alarm` | `p8_alarm` |
