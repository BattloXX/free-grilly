# Loxone integration

Grilly supports two integration paths. Grilly cannot be switched on over the network. When off, HTTP returns nothing; `online=0` indicates shutdown. MQTT Last Will reports an unexpected disconnection as `status=offline`.

## Way A: LoxBerry MQTT Gateway

Configure the MQTT broker in Settings. Subscribe the LoxBerry MQTT Gateway to `grilly-plus/<uuid>/state/#` and `grilly-plus/<uuid>/status`. Each retained state topic contains one plain value. Map, for example, `state/probe/1/temp` to an analog virtual input and `state/probe/1/connected` to a digital input. Flat changes are checked every second, with a five-minute heartbeat. `mqtt_json` (default true) controls the full `/grill` JSON at the configured interval; probes and settings remain available.

Publish plain values to `grilly-plus/<uuid>/cmd/`: `mute` (any nonempty payload), `probe/N/mute` (any), `probe/N/target` (number, 0 turns off the alarm and clears the range), `probe/N/min` (number), or `power_off` (`1`). Commands clear the concrete retained topic after processing; avoid retained commands because replay after reconnect can repeat an action. Invalid commands report on `/error`.

## Way B: direct Miniserver

Create a virtual HTTP input at `http://<grill>/api/loxone`, polling every 10 seconds. Add command recognition `p1_temp=\v` for probe 1 temperature. The response is plain text, one `key=value` per line, without authentication.

For push updates, set Loxone host to the Miniserver IP and UDP port to 7000. Create a virtual UDP input listening on port 7000, with command recognition `p1_temp=\v`. Datagrams contain semicolon-separated values and stay below 1024 bytes. A full heartbeat is sent every minute. Empty host disables UDP.

Import the XML templates in [loxone/](loxone/) and replace 192.168.1.50 with the grill IP. Configure virtual outputs using POST:

| Path | JSON body |
| --- | --- |
| `/api/alarm/mute` | `{}` |
| `/api/probes/{N}/alarm/mute` | `{}` |
| `/api/probes` | `[{"probe_id":1,"target_temperature":<v>}]` |
| `/api/probes` | `[{"probe_id":1,"minimum_temperature":<v>}]` |
| `/api/power/off` | `{}` |

Use `Content-Type: application/json`. Power off requires Basic authentication `admin:<password>` when an admin password is configured. Configure Basic authentication on virtual outputs as needed. Muting and existing probe updates follow their existing API permissions.

## Keys

Numbers use a decimal point; booleans are 0/1. Temperatures, targets, and minimums use the configured unit, with one decimal place. Disconnected probes omit temperature. Target 0 means no target; ETA -1 means unknown. Auto-off -1 means inactive; off drain -1 means unavailable. `off_hours` has one decimal place; `off_reason` is a short string. Temperature changes require 0.5 degrees since the last emitted value; ETA changes require one minute.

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
| `probe/1/min` | `p1_min` |
| `probe/1/state` | `p1_state` |
| `probe/2/temp` | `p2_temp` |
| `probe/2/connected` | `p2_conn` |
| `probe/2/target` | `p2_target` |
| `probe/2/eta_min` | `p2_eta` |
| `probe/2/alarm` | `p2_alarm` |
| `probe/2/min` | `p2_min` |
| `probe/2/state` | `p2_state` |
| `probe/3/temp` | `p3_temp` |
| `probe/3/connected` | `p3_conn` |
| `probe/3/target` | `p3_target` |
| `probe/3/eta_min` | `p3_eta` |
| `probe/3/alarm` | `p3_alarm` |
| `probe/3/min` | `p3_min` |
| `probe/3/state` | `p3_state` |
| `probe/4/temp` | `p4_temp` |
| `probe/4/connected` | `p4_conn` |
| `probe/4/target` | `p4_target` |
| `probe/4/eta_min` | `p4_eta` |
| `probe/4/alarm` | `p4_alarm` |
| `probe/4/min` | `p4_min` |
| `probe/4/state` | `p4_state` |
| `probe/5/temp` | `p5_temp` |
| `probe/5/connected` | `p5_conn` |
| `probe/5/target` | `p5_target` |
| `probe/5/eta_min` | `p5_eta` |
| `probe/5/alarm` | `p5_alarm` |
| `probe/5/min` | `p5_min` |
| `probe/5/state` | `p5_state` |
| `probe/6/temp` | `p6_temp` |
| `probe/6/connected` | `p6_conn` |
| `probe/6/target` | `p6_target` |
| `probe/6/eta_min` | `p6_eta` |
| `probe/6/alarm` | `p6_alarm` |
| `probe/6/min` | `p6_min` |
| `probe/6/state` | `p6_state` |
| `probe/7/temp` | `p7_temp` |
| `probe/7/connected` | `p7_conn` |
| `probe/7/target` | `p7_target` |
| `probe/7/eta_min` | `p7_eta` |
| `probe/7/alarm` | `p7_alarm` |
| `probe/7/min` | `p7_min` |
| `probe/7/state` | `p7_state` |
| `probe/8/temp` | `p8_temp` |
| `probe/8/connected` | `p8_conn` |
| `probe/8/target` | `p8_target` |
| `probe/8/eta_min` | `p8_eta` |
| `probe/8/alarm` | `p8_alarm` |
| `probe/8/min` | `p8_min` |
| `probe/8/state` | `p8_state` |

## Monitoring a range

With a positive target, a minimum above 0 enables range mode and the target becomes the maximum. A minimum of 0 or below selects target mode. With the target off, `pN_min` reports 0 even if a minimum has been stored.

| `pN_state` | Status |
| --- | --- |
| 0 | Disconnected or target off |
| 1 | Heating to the target |
| 2 | Target reached in target mode |
| 3 | In range, including both limits |
| 4 | Too cold |
| 5 | Too hot |
| 6 | Too cold while the lid is open |

You can send the two limits in either order. If you send only a positive target at or below the current minimum, Grilly lowers the minimum to one degree below the target, with a floor of 0. If you send only a minimum at or above the current positive target, Grilly raises the target to one degree above the minimum. With the target off, sending a minimum stores it for the next positive target. Sending target 0 on its own turns off the alarm and clears the minimum. Sending both limits in one request stores them as supplied.

In Loxone Config, connect `p1_state` to a Status block and map the values above to display text. For a push notification, trigger when `p1_alarm` is 1 and `p1_state` is 4 or 5. The state changes as soon as the probe crosses a limit. With lid pause enabled, the alarm waits 30 seconds for a low reading and suppresses low alarms while the lid is open. The range alarm depends on **Beep outside range**, and `p1_alarm` returns to 0 when muted.
