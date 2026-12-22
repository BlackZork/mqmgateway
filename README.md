# MQMGateway - MQTT gateway for modbus networks

A multithreaded C++ service that enables two-way communication and data conversion between multiple [Modbus](http://www.modbus.org/) networks and [MQTT](http://mqtt.org/) clients.

![docker build](https://github.com/BlackZork/mqmgateway/actions/workflows/main.yml/badge.svg)

Main features:

* Connects to multiple TCP and RTU modbus networks
* Handles state and availability for each configured MQTT object
* Allows reading and writing to MODBUS registers from MQTT side with custom data conversion
* Flexible MQTT state topic configuration:
  * single modbus register published as string value
  * multiple modbus registers as JSON object
  * multiple modbus registers as JSON list
  * registers from different slaves combined as single JSON list/object
  * publish on change or after every modbus poll, configurable per topic
* Full control over modbus data polling
  * read multiple register values once for multiple topics
  * read multiple register values for a single topic one by one
  * read multiple register values for a single topic once
  * registers used in multiple MQTT topics are polled only once
* Data conversion:
  * single register value to MQTT converters
  * multiple registers values to single MQTT value converters
  * support for [exprtk](https://github.com/ArashPartow/exprtk) expressions language when converting data
  * support for custom conversion plugins
  * support for conversion in both directions
* Fast modbus frequency polling, configurable per network, per MQTT object and per register
* Out of the box compatibility with [HomeAssistant](https://www.home-assistant.io/integrations/mqtt/) and [OpenHAB](https://www.openhab.org/addons/bindings/mqtt/) interfaces

MQMGateway depends on [libmodbus](https://libmodbus.org/) and [Mosquitto](https://mosquitto.org/) MQTT library. See main [CMakeLists.txt](CMakeLists.txt) for full list of dependencies. It is developed under Linux, but it should be easy to port it to other platforms.

# License

This software is dual-licensed:

* under the terms of [AGPL-3.0 license](https://www.gnu.org/licenses/agpl-3.0.html) as Open Source project
* under commercial license

For a commercial-friendly license and support please see http://mqmgateway.zork.pl.

# Third-party licenses

This software includes:

1. "A single-producer, single-consumer lock-free queue for C++" written by
Cameron Desrochers. See license terms in [LICENSE.md](readerwriterqueue/LICENSE.md)

2. "[Argh! Frustration-free command line processing](https://github.com/adishavit/argh)". License terms in [LICENSE](argh/LICENSE)

# Installation

## From sources

1. `git clone https://github.com/BlackZork/mqmgateway.git`

   You can also use `branch=<tagname>` to clone specific release or download sources from [Releases page](https://github.com/BlackZork/mqmgateway/releases)

2. Install dependencies:
   1. libspdlog
   2. libmodbus
   3. mosquitto
   4. yaml-cpp
   5. rapidJSON
   6. libc headers (recommended, for pthreads support)
   7. exprtk (optional, for exprtk expressions language support in YAML declarations)
   8. Catch2 v3 (optional, for unit tests)

3. Configure and build project:

    ```bash
    cmake -DCMAKE_INSTALL_PREFIX:PATH=/usr -S (project dir) -B (build dir)
    make
    make install
    ```

    You can add `-DWITHOUT_TESTS=1` to skip build of unit test executable.

4. Copy config.template.yaml to `/etc/modmqttd/config.yaml` and adjust it.

5. Copy `modmqttd.service` to `/etc/systemd/system` and start service:

    ```bash
      systemctl start modmqttd
    ```

## Docker image

Docker images for various architectures (i386, arm6, arm7, amd64) are available in [packages section](https://github.com/users/BlackZork/packages/container/package/mqmgateway).

1. Pull docker image using instructions provided in packages section.

1. Copy config.template.yaml and example [docker-compose file](docker-compose.yml) to working directory

1. Edit and rename config.template.yaml to config.yaml. In docker-compose.yml adjust devices section to provide serial modbus devices from host to docker container.

1. Run `docker-compose up -d` in working directory to start service.

# <a name="Logging"></a>Logging

modqmttd has six log levels: *critical, error, warning, info, debug, trace*, numbered from 1 to 6. When debugging, you can increase the default *info* log level by passing `--loglevel <level>` to modmqttd:

```bash
modmqttd --config=<path> --loglevel=trace
```

or setting log_level in `config.yaml`

DEBUG is more useful for general troubleshooting, TRACE generates a lot of output and is not recommended for production use.

# Configuration

modmqttd configuration file is in YAML format. It is divided into three main sections:

* modmqttd section contains information about custom plugins
* modbus section contains modbus network definitions and slave specific configuration.
* mqtt section contains MQTT broker connection parameters and modbus register mappings to MQTT topics

For quick example see [config.template.yaml](modmqttd/config.template.yaml) in source directory.

## Configuration values

* timespan format: "([0-9]+)(ms|s|min)"

  Used for various timeout interval configuration entries

## modmqttd section

* **converter_search_path** (optional)

  List of paths where to search for converter plugins. If path does not start with '/' then it is treated as relative to current working directory

* **converter_plugins** (optional)

  List of converter plugins to load. Modmqttd search for plugins in all directories specified in converter_search_path list

* **log_level** (optional)

  Set log verbosity if not set from command line. See [Logging](#Logging) for available log levels.

## modbus section

Modbus section contains a list of modbus networks modmqttd should connect to.
Modbus network configuration parameters are listed below:

* **name** (required)

  Unique name for network - referenced in MQTT mappings.

* **response_timeout** (optional, default 500ms)

  A default timeout interval used to wait for modbus response. See modbus_set_response_timeout(3) for details.

* **response_data_timeout** (optional, default 0)

  A default timeout interval used to wait for data when reading response from modbus device. See modbus_set_byte_timeout(3) for details.

* **delay_before_first_command** (timespan, optional, default 0ms)

  Required silence period before issuing first modbus command to a slave. This delay is applied only when gateway switches to a different slave.

  This option is useful for RTU networks with a mix of very slow and fast responding slaves. Adding a delay before slow slave
  can significantly reduce amount of read errors if modmqttd is configured to poll very fast.

* **delay_before_command** (timespan, optional, default 0ms)

  Same as delay_before_first_command, but a delay is applied to every modbus command sent on this network.

* **read_retries** (optional, default 1)

  Number of retries issued after a failed read, *in addition to* the initial read, so the total number of
  attempts before giving up is `read_retries + 1`. The default of `1` means one initial read plus one retry
  (two attempts total); `0` means a single attempt with no retry. The retry counter resets on the first
  successful read, so a transient miss that a retry recovers does not affect availability. Only once every
  attempt has failed is a `"0"` published to the availability topic of each object that uses the failed
  register in its `state` or `command` section.

* **write_retries** (optional, default 2)

  Number of retries issued after a failed write, *in addition to* the initial write, so the total number of
  attempts is `write_retries + 1` (the default of `2` means one write plus two retries, three attempts total).

* **RTU device settings**

  For details, `see modbus_new_rtu(3)`

  * **device** (required)

    A path to modbus RTU device

  * **baud** (required)

    The baud rate of the communication

  * **parity** (required)

    N for none, E for even, O for odd

  * **data_bit** (required)

    the number of data bits (5,6,7,8)

  * **stop_bit** (required)

    serial port stop bit value (0 or 1)

  * **rtu_serial_mode** (optional)

    serial port mode: rs232 or rs485. See `modbus_rtu_set_serial_mode(3)`

  * **rtu_rts_mode** (optional)

    modbus Request To Send mode (up or down). See `modbus_rtu_set_rts(3)`

  * **rtu_rts_delay_us** (optional)

    modbus Request To Send delay period in microseconds. See `modbus_rtu_set_rts_delay(3)`

* **TCP/IP device settings**

  * **address**

    IP address of a device

  * **port**

    TCP port of a device

* **watchdog** (optional)

  An optional configuration section for modbus connection watchdog. Watchdog monitors modbus command errors. If there is no successful command execution in *watch_period*, then it restarts the modbus connection.

  Additionally, for RTU network the *device* path is checked on the first error and then in small (300ms) time periods. If modbus RTU device is unplugged, then connection is restarted.

  * **watch_period** (optional, timespan, default=auto)

  The amount of time after which the connection should be reestablished if there has been no successful execution of a modbus command in this period. If not set in the configuration, then this value will be automatically set to twice the minimum refresh value for all topics on the given network, but no less than 10 seconds.
  
* **slaves** (optional)
  An optional slave list with modbus specific configuration like register groups to poll (see poll groups below) and timing constraints

  * **address** (required)

      Modbus slave address. Multiple comma-separated values or ranges are supported like this: `1,2,3-10,12,30`

  * **name** (optional)

      Name for use in topic `${slave_name}` placeholder.

  * **delay_before_first_command** (timespan, optional)

      Same as global *delay_before_first_command* but applies to this slave only.

  * **delay_before_command** (timespan, optional)

      Same as global *delay_before_command* but applies to this slave only.

  * **response_timeout** (optional)

    Overrides modbus.response_timeout for this slave

  * **response_data_timeout** (optional)

    Overrides modbus.response_data_timeout for this slave

  * **read_retries** (optional)

    A number of retries after a modbus read command to this slave fails. Uses the global *read_retries* if not defined.

  * **write_retries** (optional)

    A number of retries after a modbus write command to this slave fails. Uses the global *write_retries* if not defined.

  * **write_mode** (optional)

    Override write mode for single register write operations for all registers on this slave. See [MQTT commands section](#a-commands-section) for more info.

  * **poll_groups** (optional)

      An optional list of modbus register address ranges that will be polled with a single modbus_read_registers(3) call.

      An example poll group definition to poll 20 INPUT registers at once:

      ```yaml
        poll_groups:
          - register: 1
            register_type: input
            count: 20
      ```

      This definition allows using single modbus read call to read all data that is needed
      for multiple topics declared in MQTT section. If there are no topics that use modbus data from
      a poll group then that poll group is ignored.

      If MQTT topic uses its own register range and this range overlaps a poll group like this:

      ```yaml
        slaves:
          - address: 1
            poll_groups:
              - register: 1
                register_type: input
                count: 20
        […]
        state:
          - name: humidity
            register: 1.18
            register_type: input
            count 5
      ```

      then poll group will be extended to count=23 to issue a single call for reading all data needed for `humidity` topic in single modbus read call.

## MQTT section

The MQTT section contains broker definition and modbus register mappings. Mappings describe how modbus data should be published as MQTT topics.

* **client_id** (required)

  name used to connect to MQTT broker.

* **refresh** (timespan, optional, default 5s)

  A timespan used to poll modbus registers. This setting is propagated
  down to an object and register definitions. If this value is less than the target network can handle
  then newly scheduled read commands will be merged with those already in modbus command queue.

* **publish_mode** (string, optional, default on_change)

  A default mode for publishing MQTT values for all topics, that do not have their own `publish_mode` declared.
  
  * **on_change**: publish new MQTT value only if it is different from the last published one.
  * **every_poll**: publish new MQTT value after every modbus register read.
  * **once**: publish MQTT value only once after the first successful read of modbus registers. You need to restart modmqttd to re-read already published value.

* **publish_inf_nan** (string, optional, default null)

  How NaN and infinite values are published on topics that do not have their own `publish_inf_nan`
  declared. JSON has no notation for these values, so choose the form your subscribers can read:

  * **null**: `null`.
  * **literal**: `NaN`, `Infinity` and `-Infinity`. Not valid JSON, but Python's `json` module and
    some other parsers read it.
  * **string**: `"NaN"`, `"Infinity"` and `"-Infinity"`, in quotes.

  The value can be written with or without quotes; an unquoted `null` works too.
  See [NaN and infinity](#nan-and-infinity) for details.


* **broker** (required)

  This section contains configuration settings used to connect to MQTT broker.

  * **host** (required)

    MQTT broker IP address

  * **port** (optional, default 1883 for plain MQTT or 8883 for MQTT over TLS)

    MQTT broker TCP port

  * **keepalive** (optional, default 60s)

    The number of seconds after which the bridge should send a ping if no other traffic has occurred.

  * **username** (optional)

    The username to be used to connect to MQTT broker

  * **password** (optional)

    The password to be used to connect to MQTT broker

  * **tls** (optional)

    This option enables TLS for connecting to MQTT broker

    * **cafile** (optional)

      Path to a file containing the PEM encoded trusted CA certificate files.
      If this option is not set, OS provided CA certificates are used.

* **objects** (required)

A list of topics where modbus values are published to MQTT broker and subscribed for writing data received from MQTT broker to modbus registers.

* **topic** (required)

  The base name for modbus register mapping. A mapping must contain at least one of following sections:

  * *commands* - for writing to modbus registers
  * *state* - for reading modbus registers
  * *availability* - for checking if modbus data is available.

  Topic can contain placeholders for modbus network and slave properties in form `${placeholder_name}`. Following placeholders are supported:

  * *slave_address* - replaced by modbus slave address value
  * *slave_name* - replaced by name set in `modbus.slaves` section
  * *network_name* - replaced by modbus network name

### Topic default values:

* **refresh** (optional)

  Overrides `mqtt.refresh` for all state and availability sections in this topic

* **network** (optional)

  Sets default network name for all state, commands and availability sections in this topic.

  Multiple comma-separated values are supported. If more than one value is set, then you have to include `${network}` placeholder in `topic` value.

* **slave** (optional)

  Sets default modbus slave address for all state, commands and availability sections in this topic.

  Multiple values are supported as comma-separated list of numbers or number ranges like this:

      1,2,3,5-18,21

  If more than one value is set, then you have to include `${slave_address}` or `${slave_name}` in `topic` value.

  For examples see [Multi-device definitions](#multi-device-definitions) section.

* **publish_mode** (optional)

  Overrides `mqtt.publish_mode` for this topic. See `mqtt.publish_mode` for available modes.

* **publish_inf_nan** (optional)

  Overrides `mqtt.publish_inf_nan` for this topic. See `mqtt.publish_inf_nan` for available values.

* **retain** (optional, default true)

  Sets the [MQTT RETAIN](https://docs.oasis-open.org/mqtt/mqtt/v5.0/os/mqtt-v5.0-os.html#_Toc3901104) flag for 
  all messages published for this topic. Changes state value updates in the following way:

  1. If retain = true:
      * state value is published immediately after initial poll
      * just before the availability flag changes its value from 0 to 1, the current state value is published 

  1. If retain = false:

      When publish_mode is set to "every_poll" then the publishing behavior is the same as when `retain` flag 
      is set to 'true'. The only difference is that all messages are published with the MQTT RETAIN flag set to false.

      If publish_mode is set to "on_change", then:

        * initial poll sets initial state, but does not publish it.
        * all subsequent state changes are published with the MQTT RETAIN flag set to false
        * availability topic messages are always published with the MQTT RETAIN flag set to true
        * if one of state registers was unavailable, only the availability flag is published after the first successful read of state registers.
        * after reconnecting to the MQTT broker only the availability topic is republished. The state topic is published
          again only when its value changes.

        This mode guarantees that the subscriber receives only recent changes. State value that
        was set before the initial poll or during read error period will not be published.

        The only one exception is that modmqttd after start will send a zero-byte payload to a topic
        with retain flag set to false - to delete old retained message if any.

      if publish_mode is set to "once", then state is published only once just after initial poll.

### <a name="a-commands-section"></a>A *commands* section

A single command is defined using following settings.

* **name** (required)

  A command topic name to subscribe. Full name is created as `topic_name/command_name`

* **register** (required)

  Modbus register address in the form of `<network_name>.<slave_id>.<register_number>`
  If `register_number` is a decimal, then first register address is 1.
  If `register_number` is a hexadecimal, then first register address is 0.

  `network_name` and `slave_id` are optional if default values are set for a topic

* **register_type** (required)

    Modbus register type: coil, holding

* **count** (optional)

    Number of registers to write. If set to > 1, then modbus_write_registers(3)/modbus_write_bits(3) is called.

* **write_mode** (optional)

  * `auto`: use 'write single coil/register (fn05 or fn06)' function if count == 1, 'write multiple coils/registers' (fn15 or fn16) otherwise.
  * `force_multiple_registers`: always use fn15 or fn16 when writing.

* **converter** (optional)

  The name of function that should be called to convert MQTT value to uint16_t value. Format of function name is `plugin name.function name`. See converters for details.

* **null_as_nan** (optional, default false)

  When true, a `null` payload is passed to the converter as NaN instead of being rejected. Use it
  with a float converter when the publisher sends `null` for a missing value. A converter that
  writes integers still rejects it. See [NaN and infinity](#nan-and-infinity).

Example of MQTT command topic declaration:

```yaml
objects:
- topic: test_switch
  commands:
    - name: set
      register: tcptest.1.2
      register_type: holding
      converter: std.divide(100)
```

Publishing value 100 to topic test_switch/set will write value 1 to register 2 on slave 1.

Unless you provide a custom converter modmqttd expects register value as UTF-8 string value or JSON array with register values. You must provide exactly the same number of values as registers to write.

A payload holding a single number may have spaces, tabs or a line end around it, and NUL bytes
after it, as a client sending a line of text or a C string does. An empty payload, one holding only
those characters, or one with more data after a NUL byte is rejected.

A whole number written to a register without a converter, or through a converter that writes
integers, can be given as:

* decimal: `10`, `-10`, `+10`
* hexadecimal after `0x`: `0x1F`, `-0x10`
* octal after `0o`: `0o17`

Leading zeroes do not select a base: `010` is ten. An element of a JSON array written without a
converter is a JSON number, so only the decimal form applies there.

A number that does not fit the registers it is written to is rejected, never wrapped or clamped:
the error is logged and nothing is written. The limits are 0 to 65535 for a register without a
converter, and the range of the type for a converter: `std.uint16` rejects `65536` and `-1`,
`std.int32` rejects `2147483648`.

### The *state* section

  The state sections define how to publish modbus data to MQTT broker.
  State can be mapped to a single register, an unnamed and a named list of registers. Following table shows what kind of output is generated for each type:

  | Value type | Default output |
  | --- | --- |
  | single register | uint16_t register data as string |
  | unnamed list | JSON array with uint16_t register data as string |
  | named list | JSON map with values as uint16_t register data as string |

  It is also possible to combine and output an unnamed list of registers as a single value using converter. See converters section for details.

  Register list can be defined in two ways:

  1. As starting register and count:

  ```yaml
  state:
    name: mqtt_combined_val
    converter: std.int32
    register: net.1.12
    count: 2
  ```

  This declaration creates a poll group. Poll group is read from modbus slave using a single
  modbus_read_registers(3) call. Overlapping poll groups are merged with each other and with
  poll groups defined in modbus section.

  2. as list of registers:

  ```yaml
  state:
    - name: humidity
      register: net.1.12
      register_type: input
      # optional
      converter: std.divide(100,2)
    - name:  temp1
      register: net.1.300
      register_type: input
  ```

  This declaration do not create a poll group, but allows constructing MQTT topic data
  from different slaves, even on different modbus networks. On exception is if there are poll groups defined in modbus section, that overlaps state register definitions. In this case
  data is polled using poll group.

  * **refresh**

    Overrides `mqtt.refresh` for this state topic


  When state is a single modbus register value:

  * **name**

    The last part of topic name where value should be published. Full topic name is created as `topic_name/state_name`

  * **register** (required)

    Modbus register address in the form of <network_name>.<slave_id>.<register_number>
    If `register_number` is a decimal, then first register address is 1.
    If `register_number` is a hexadecimal, then first register address is 0.

    `network_name` and `slave_id` are optional if default values are set for a topic

  * **register_type** (optional, default: `holding`)

    Modbus register type: coil, bit, input, holding

  * **count** (optional, default: 1)

     If defined, then this describes register range to poll. Register range is always
     polled with a single modbus_read_registers(3) call

  * **converter** (optional)

    The name of function that should be called to convert register uint16_t value to MQTT UTF-8 value. Format of function name is `plugin_name.function_name`. See converters for details.

  The following examples show how to combine *name*, *register*, *register_type*, and *converter* to output different state values:

  1. single value

  ```yaml
  state:
    name: mqtt_val
    register: net.1.12
    register_type: coil
  ```

  2. unnamed list, each register is polled with a separate modbus_read_registers call

  ```yaml
  state:
    name: mqtt_list
    registers:
      - register: net.1.12
        register_type: input
      - register: net.1.100
        register_type: input
  ```

  3. multiple registers converted to single MQTT value, polled with single modbus_read_registers call

  ```yaml
  state:
    name: mqtt_combined_val
    converter: std.int32
    register: net.1.12
    count: 2
  ```

  4. named list (map)

  ```yaml
  state:
    - name: humidity
      register: net.1.12
      register_type: input
      # optional
      converter: std.divide(100,2)
    - name:  temp1
      register: net.1.13
      register_type: input
  ```

In all of above examples *refresh* can be added at any level to set different values to
whole list or a single register.

Lists and maps can be nested if needed:

```yaml
state:
  - name: humidity
    register: net.1.12
    count: 2
    converter: std.float()
  - name: other_params
    registers:
      - name: "temp1"
        register: net.1.14
        count: 2
        converter: std.int32()
      - name: "temp2"
        register: net.1.16
        count: 2
        converter: std.int32()
```

MQTT output: `{"humidity": 32.45, "other_params": { "temp1": 23, "temp2": 66 }}`

### The *availability* section

For each *state* topic there is another *availability* topic defined by default. If all data required for a *state* is read from the Modbus registers without errors, the value "1" is published by default. If there is a network or device error when polling register data value "0" is published. This is the default behavior if the *availability* section is not defined.

Availability flag is always published after the state value. If the availability flag is 0, then the current state value may contain outdated or invalid data or may not be published at all.

*Availability* section extends this default behavior by defining a single or list of modbus registers that should be read to check if state data is valid. This could be i.e. some fault indicator or hardware switch state.

Configuration values:

* **name** (required)

  The last part of topic name where availability flag should be published. Full topic name is created as `topic.name/availability.name`

* **register** (required)

  Modbus register address in the form of <network_name>.<slave_id>.<register_number>
  If `register_number` is a decimal, then first register address is 1.
  If `register_number` is a hexadecimal, then first register address is 0.

  `network_name` and `slave_id` are optional if default values are set for a topic

* **register_type** (required)

  Modbus register type: coil, input, holding

* **count**

    If defined, then this describes register range to poll. Register range is always
    polled with a single modbus_read_registers(3) call

* **converter** (optional)

  The name of function that should be called to convert register uint16_t values to MQTT UTF-8 value. Format of function name is `plugin_name.function_name`. See converters for details.
  After conversion, MQTT value is compared to available_value. "1" is published if values are equal,
  otherwise "0".

* **available_value** (optional, default 1)

  Expected MQTT value read from availability register (or list of registers passed to converter) when availability flag should be set to "1". If other value is read then availability flag is set to "0".
  It is a whole number in the same notation as a command payload: decimal, hexadecimal after `0x` or octal after `0o`.

**register**, **register_type** can form a **registers:** list when multiple registers should be read. In this case converter is mandatory and no nesting is allowed. See examples in state section.

## Data conversion

Data read from modbus registers is by default converted to string and published to MQTT broker.

modmqttd uses conversion plugins to convert state data read from modbus registers to MQTT value and command MQTT payload to register value, for example to combine multiple modbus registers into single value, use mask to extract one bit, or perform some simple divide operations.

Converter can also be used to convert MQTT command payload to register value.

Converter arguments can be passed in single or double quotes. Positional and key arguments are supported. All examples below sets the same arguments for `std.divide`:

```yaml
  converter: std.divide(20, low_first=true)
  converter: std.divide(20, true)
  converter: std.divide(low_first=true, divisor=20)
```

Most converters are designed for a fixed number of registers - one for `std.int16`, two for
`std.int32`, four for `std.int64`. When the configured `count` does not match, modmqttd reports it
once at startup and carries on:

```
config warning(line 19): converter std.int32() is designed for 2 register(s), but this register has 1
```

Whether the mismatch also stops that value from being converted is up to the converter: `std.int32`
reads whatever it is given, `std.float32` and `std.float64` refuse anything but their own width.
Converters that work with any number of registers, such as `std.divide` and `std.string`, are never
reported.

### NaN and infinity

A float register can hold NaN ("not a number") or positive or negative infinity, and some devices
report a missing reading as NaN. `std.float32`, `std.float64` and `expr.evaluate` carry these values
in both directions.

When publishing, `publish_inf_nan` (see [MQTT section](#mqtt-section)) selects how they are written:

* `null` (default): `null`
* `literal`: `NaN`, `Infinity`, `-Infinity`
* `string`: `"NaN"`, `"Infinity"`, `"-Infinity"`

The same form is used inside a JSON object or list and on a topic that publishes a single value, so
with `string` a single value topic receives `"NaN"` including the quotes. Two float32 values where
the first one is NaN are published as `[null,1.5]`, `[NaN,1.5]` or `["NaN",1.5]`. NaN is written the
same way whatever its sign bit, and `precision` does not change these forms.

A command written through a float converter accepts:

* `NaN`, `Infinity` and `-Infinity`, and the other spellings C's `strtod` reads, such as `nan`,
  `inf` or `-INF`
* any of these in double quotes, such as `"NaN"`. A quoted ordinary number such as `"1.5"` is still
  rejected.
* `null`, but only when the command sets `null_as_nan: true`

The value is written to the registers as its IEEE 754 bit pattern. `expr.evaluate` writes it only
when `write_as` is a float type (`flt32`, `flt32bs`, `flt64` or `flt64bs`).

Every converter that writes an integer rejects NaN and infinity, including `std.divide`,
`std.multiply` and the default handling of a command without a converter. The error is logged and
nothing is written to the device.

### Standard converters

Converter functions are defined in libraries dynamically loaded at startup.
modmqttd contains *std* library with basic converters ready to use:

* **divide(divisor, precision=-1, low_first=false, swap_bytes=false)**

  Usage: state, command

  Divides value by `divisor` and rounds to `precision` digits after the decimal. Default precision is C++ default (usually six digits).
  For modbus data supports uint16 in single register and uint32 value in two registers.
  For int32 mode the first modbus register holds higher byte, the second holds lower byte if `low first` is false.
  With `low_first=true` argument the first modbus register holds lower byte, the second holds higher byte.
  With `swap_bytes=true` argument bytes in both modbus registers will be swapped before division

* **multiply(multipler, precision=-1, low_first=false, swap_bytes=false)**

  Usage: state, command

  Multiples value. See **divide** for description of `precision`, `low_first` and `swap_bytes` arguments.

* **int8(first=false)**

  Usage: state

  Parses and writes modbus register data as signed int8. The second byte is parsed by default, set `first=true` to read the first byte.

* **uint8(first=false)**

  Usage: state

  Parses and writes modbus register data as unsigned int8. Second byte is parsed by default, set `first=true` to read the first byte.

* **int16(swap_bytes=false)**

  Usage: state, command

  Parses and writes modbus register data as signed int16. See **divide** for description of `swap_bytes` argument.

* **uint16(swap_bytes=false)**

  Usage: state, command

  Parses and writes modbus register data as unsinged int16. See **divide** for description of `swap_bytes` argument.

* **bcd16(swap_bytes=false)**

  Usage: state, command

  Parses and writes four binary-coded decimal (BCD) digits in one register, one digit in each
  4-bit group: `0x1234` is `1234`, so the value range is 0-9999. A register with a digit above 9,
  such as `0x000A`, is not BCD: the conversion fails and is logged, and nothing is published for
  that poll. A command value outside 0-9999 is refused the same way. See **divide** for
  description of `swap_bytes` argument.

* **int32(low_first=false, swap_bytes=false)**

  Usage: state, command

  Combines two modbus registers into one 32bit value or writes 32bit MQTT value to two modbus registers. See **divide** for description of `low_first` and `swap_bytes` arguments.

* **uint32(low_first=false, swap_bytes=false)**

  Usage: state, command

  Same as int32, but modbus registers are interpreted as unsigned int32.

* **float32(precision=-1, low_first=false, swap_bytes=false)**

  Usage: state, command

  Combines two modbus registers into one 32bit float or writes MQTT value to two modbus registers as float.
  Without arguments the first modbus register holds higher byte, the second holds lower byte.
  With 'low_first' argument the first modbus register holds lower byte, the second holds higher byte.

  If 'swap_bytes' is defined, then bytes in both registers are swapped before reading and writing. Float value stored on four bytes `ABCD` will be written to modbus registers R0, R1 as:

  - no arguments: R0=_AB_, R1=_CD_
  - low_first=true: R0=_CD_, R1=_AB_
  - swap_bytes=true: R0=_BA_, R1=_DC_
  - low_first=true and swap_bytes=true: R0=_DC_, R1=_BA_

* **int64(low_first=false, swap_bytes=false)**

  Usage: state, command

  Combines four modbus registers into one 64bit value or writes 64bit MQTT value to four modbus registers.
  Set `count: 4` on the register. See **divide** for description of `low_first` and `swap_bytes` arguments,
  which work as for **int32** but reverse the order of all four registers.

  Given fewer than four registers the value is built from the ones that are there and is never sign
  extended. That is rarely what you want, so modmqttd logs a warning at startup when the configured
  `count` is not four.

* **uint64(low_first=false, swap_bytes=false)**

  Usage: state, command

  Same as int64, but modbus registers are interpreted as unsigned int64. A value above
  9223372036854775807 keeps its digits instead of being published as a negative number.

  A command payload is read as an unsigned value too, so a leading `-` is rejected rather than
  wrapping around to a very large number.

  Note that a value above 9007199254740991 (2^53) loses precision in consumers that parse JSON
  numbers as doubles, which includes Home Assistant, Node-RED and anything written in JavaScript.
  This affects only topics published as a JSON object or list; a scalar state topic carries the
  value as text and is exact.

* **float64(precision=-1, low_first=false, swap_bytes=false)**

  Usage: state, command

  Combines four modbus registers into one 64bit float (a double) or writes MQTT value to four modbus
  registers as double. Set `count: 4` on the register - unlike int64, any other register count is an
  error, because a double needs exactly its own bit pattern.

  Word and byte order work as for **float32**, extended to four registers. A double value stored on
  eight bytes `ABCDEFGH` will be written to modbus registers R0, R1, R2, R3 as:

  - no arguments: R0=_AB_, R1=_CD_, R2=_EF_, R3=_GH_
  - low_first=true: R0=_GH_, R1=_EF_, R2=_CD_, R3=_AB_
  - swap_bytes=true: R0=_BA_, R1=_DC_, R2=_FE_, R3=_HG_
  - low_first=true and swap_bytes=true: R0=_HG_, R1=_FE_, R2=_DC_, R3=_BA_

* **bitmask(mask=0xffff)**

  Usage: state

  Applies a mask to value read from modbus register.

* **bit(bit)**

  Usage: state (single holding or input register)

  Returns 1 if given bit is set, 0 otherwise

* **string**

  Usage: state, command

  Parses and writes modbus register data as string.
  Register data is expected as C-Style string in UTF-8 (or ASCII) encoding, e.g. `0x4142` for the string _AB_.
  If there is no Null 0x0 byte at the end, then string size is determined by the number of registers, configured using the `count` setting.

  When writing, converters puts all bytes from MQTT payload into register bytes. If payload is shorter, then remaining bytes are zeroed.

* **map(map)**
  Usage: state, command (single register only)

  Arguments:
    - map specification as `"{register_value1: mqtt_value1, register_value2: mqtt_value2}"`

  Returns MQTT value that is mapped to a single register value. If read register value is not mapped then its value is published as is.
  Map key must be a single 16-bit value, decimal or hexadecimal after `0x`. All keys must be unique.
  Map value can be a 32-bit int value or a string. All values must be unique.
  Special characters `{}:,"\` must be escaped with `\`.

  When used in command section reverse mapping is done.

  Examples:

  ```yaml
  converter: std.map('{1:11, 0x2:"two", 3:"escaped: \""}')
  ```

  Due to YAML limitation, no space between key and value is allowed, unless you use `|` format:

  ```yaml
    converter: |
      std.map('{1: 11, 0x2: 2}')
  ```

  Curly braces are optional:

  ```yaml
    converter: std.map('1:-1,6:9,8:"42"')
  ```

* **debug(pretty_print=false)**

  Usage: state

  Publishes all numeric and string interpretations of the register data as a JSON object.
  Useful for commissioning — attach it to a state topic to discover the correct converter
  and arguments for a device register without restarting the daemon.

  The JSON keys are converter call strings that can be copy-pasted directly into `config.yaml`
  once the correct interpretation is identified.

  For a **single register** the output contains `raw`, `hex`, `int16`, `uint16`, `bcd16`, and
  `string` sections:

  ```json
  {
    "raw": [41394],
    "hex": ["0xA1B2"],
    "int16": { "std.int16": -24142, "std.int16(swap_bytes=true)": -19807 },
    "uint16": { "std.uint16": 41394, "std.uint16(swap_bytes=true)": 45729 },
    "bcd16": { "std.bcd16": null, "std.bcd16(swap_bytes=true)": null },
    "string": "¡²"
  }
  ```

  A `bcd16` reading is `null` when the register is not BCD in that byte order, as `0xA1B2` is in
  both: it has digits above 9.

  For **two registers** the output contains `raw`, `hex`, `int32`, `uint32`, `float32`, and `string` sections.
  All four word-order/byte-swap combinations are shown for 32-bit types:

  ```json
  {
    "raw": [41394, 50132],
    "hex": ["0xA1B2", "0xC3D4"],
    "int32": {
      "std.int32": -1582119980,
      "std.int32(low_first=true)": -1009475150,
      "std.int32(swap_bytes=true)": -1298017085,
      "std.int32(low_first=true,swap_bytes=true)": -725372255
    },
    "uint32": { "std.uint32": 2712847316, "...": "..." },
    "float32": {
      "std.float32": -1.234567,
      "std.float32(low_first=true)": "nan",
      "...": "..."
    },
    "string": "¡²ÃÔ"
  }
  ```

  Special float values are encoded as strings: `"nan"`, `"inf"`, `"-inf"`.

  For **four registers** the output contains `raw`, `hex`, `int64`, `uint64`, `float64`, and
  `string` sections, again in all four word-order/byte-swap combinations:

  ```json
  {
    "raw": [41394, 50132, 58870, 5928],
    "hex": ["0xA1B2", "0xC3D4", "0xE5F6", "0x1728"],
    "int64": {
      "std.int64": -6795153568590063832,
      "std.int64(low_first=true)": 1668836509950976434,
      "std.int64(swap_bytes=true)": -5574940925582039017,
      "std.int64(low_first=true,swap_bytes=true)": 2889049152959001249
    },
    "uint64": { "std.uint64": 11651590505119487784, "...": "..." },
    "float64": { "std.float64": -2.348063990820002e-146, "...": "..." },
    "string": "..."
  }
  ```

  For **any other register count** only `raw`, `hex`, and `string` sections are emitted — no
  numeric interpretation is attempted. Use `count: 2` or `count: 4` on a dedicated debug state
  entry to inspect a specific group of registers.

  Set `pretty_print=true` to emit indented JSON (useful when inspecting payloads in a terminal).

  ```yaml
  state:
    register: device1.slave1.100
    register_type: holding
    count: 2
    converter: std.debug(pretty_print=true)
  ```

### Converter usage examples

Converter can be added to modbus register in state and command section.

When a state is a single modbus register:

```yaml
  state:
    register: device1.slave2.12
    register_type: input
    converter: std.divide(10,2)
```

When a state is combined from multiple modbus registers:

```yaml
  state:
    register: device1.slave2.12
    register_type: input
    count: 2
    converter: std.int32()
```

When a MQTT command payload should be converted to register value:

```yaml
  commands:
    - name: set_val
      register: device1.slave2.12
      register_type: input
      converter: std.divide(10)
```

When an availability value should be computed from multiple registers:

```yaml
  availability:
    register: device1.slave2.12
    register_type: input
    count: 2
    converter: std.int32()
    available_value: 65537
```


### Exprtk converter.

Exprtk converter allows using exprtk expression language to convert register data to MQTT value.
Register values are defined as `R0..Rn` variables.

* **evaluate(expression, precision=-1, write_as="", low_first=false)**

  Usage: state, command

  Evaluates [exprtk expression](http://www.partow.net/programming/exprtk/) with:
  
  * up to 10 registers as variables R0-R9 variables when used in `state` section.
  * M0 as MQTT value when used in `commands` section

  The following custom functions for 32-bit numbers are supported in the expression.
  `ABCD` means a number composed of the byte array `[A, B, C, D]`,
  where `A` is the most significant byte (MSB) and `D` is the least-significant byte (LSB).
  * `int32(R0, R1)`: Cast to signed integer `ABCD` from `R0` == `AB` and `R1` == `CD`.
  * `int32(R1, R0)`: Cast to signed integer `ABCD` from `R0` == `CD` and `R1` == `AB`.
  * `int32bs(R0, R1)`: Cast to signed integer `ABCD` from `R0` == `BA` and `R1` == `DC`.
  * `int32bs(R1, R0)`: Cast to signed integer `ABCD` from `R0` == `DC` and `R1` == `BA`.
  * `uint32(R0, R1)`: Cast to unsigned integer `ABCD` from `R0` == `AB` and `R1` == `CD`.
  * `uint32(R1, R0)`: Cast to unsigned integer `ABCD` from `R0` == `CD` and `R1` == `AB`.
  * `uint32bs(R0, R1)`: Cast to unsigned integer `ABCD` from `R0` == `BA` and `R1` == `DC`.
  * `uint32bs(R1, R0)`: Cast to unsigned integer `ABCD` from `R0` == `DC` and `R1` == `BA`.
  * `flt32(R0, R1)`: Cast to float `ABCD` from `R0` == `AB` and `R1` == `CD`.
  * `flt32(R1, R0)`: Cast to float `ABCD` from `R0` == `CD` and `R1` == `AB`.
  * `flt32bs(R0, R1)`: Cast to float `ABCD` from `R0` == `BA` and `R1` == `DC`.
  * `flt32bs(R1, R0)`: Cast to float `ABCD` from `R0` == `DC` and `R1` == `BA`.

  Custom functions for 64-bit numbers, which span four registers.
  `ABCDEFGH` means a number composed of the byte array `[A, B, C, D, E, F, G, H]`,
  where `A` is the most significant byte (MSB) and `H` is the least-significant byte (LSB).
  * `int64(R0, R1, R2, R3)`: Cast to signed integer `ABCDEFGH` from `R0` == `AB`, `R1` == `CD`, `R2` == `EF` and `R3` == `GH`.
  * `int64(R3, R2, R1, R0)`: Cast to signed integer `ABCDEFGH` from `R0` == `GH`, `R1` == `EF`, `R2` == `CD` and `R3` == `AB`.
  * `int64bs(R0, R1, R2, R3)`: Cast to signed integer `ABCDEFGH` from `R0` == `BA`, `R1` == `DC`, `R2` == `FE` and `R3` == `HG`.
  * `int64bs(R3, R2, R1, R0)`: Cast to signed integer `ABCDEFGH` from `R0` == `HG`, `R1` == `FE`, `R2` == `DC` and `R3` == `BA`.
  * `uint64(R0, R1, R2, R3)`: Cast to unsigned integer `ABCDEFGH` from `R0` == `AB`, `R1` == `CD`, `R2` == `EF` and `R3` == `GH`.
  * `uint64(R3, R2, R1, R0)`: Cast to unsigned integer `ABCDEFGH` from `R0` == `GH`, `R1` == `EF`, `R2` == `CD` and `R3` == `AB`.
  * `uint64bs(R0, R1, R2, R3)`: Cast to unsigned integer `ABCDEFGH` from `R0` == `BA`, `R1` == `DC`, `R2` == `FE` and `R3` == `HG`.
  * `uint64bs(R3, R2, R1, R0)`: Cast to unsigned integer `ABCDEFGH` from `R0` == `HG`, `R1` == `FE`, `R2` == `DC` and `R3` == `BA`.
  * `flt64(R0, R1, R2, R3)`: Cast to 64-bit float `ABCDEFGH` from `R0` == `AB`, `R1` == `CD`, `R2` == `EF` and `R3` == `GH`.
  * `flt64(R3, R2, R1, R0)`: Cast to 64-bit float `ABCDEFGH` from `R0` == `GH`, `R1` == `EF`, `R2` == `CD` and `R3` == `AB`.
  * `flt64bs(R0, R1, R2, R3)`: Cast to 64-bit float `ABCDEFGH` from `R0` == `BA`, `R1` == `DC`, `R2` == `FE` and `R3` == `HG`.
  * `flt64bs(R3, R2, R1, R0)`: Cast to 64-bit float `ABCDEFGH` from `R0` == `HG`, `R1` == `FE`, `R2` == `DC` and `R3` == `BA`.

  The four integer helpers are not available on 32-bit ARM (armv6 and armv7), where a 64-bit integer
  cannot be computed exactly. There modmqttd refuses to start instead of publishing a rounded value,
  and the error names the helper. Use the `std.int64` or `std.uint64` converter on those platforms.
  `flt64` and `flt64bs` work on all supported platforms.

  Custom functions for 16-bit numbers `[A,B]`:
  * `int16(R0)`: Cast uint16 value from `R0` == `AB` to int16
  * `int16bs(R0)`: Cast uint16 value from `R0` == `BA` to int16
  * `uint16bs(R0)`: Read uint16 value from `R0` == `BA`
  * `bcd16(R0)`: Read four binary-coded decimal (BCD) digits from `R0`, e.g. `0x1234` as `1234`
  * `bcd16bs(R0)`: Read four BCD digits from `R0` with its bytes swapped, e.g. `0x3412` as `1234`

  The BCD functions follow **bcd16** in [Standard converters](#standard-converters): the value
  range, and what happens to a register that is not BCD or a written value outside 0-9999.

  All of the above functions can be used as `write_as` helper to store an expression value in modbus registers during writing. 
  Additionally, the `low_first` argument can be used to store `ABCD` int32/float value as `RO`=`CD`, `R1`=`AB`.
  A 64-bit helper writes four registers, and `low_first` reverses all four of them.

  `precision` adds that many decimal places to any result, so an integer comes out as `42.00`. Leave
  it unset for an integer helper. On a topic that publishes JSON there is a second reason to: a
  precision of 1 or more rounds an `int64` or `uint64` value to about 15 digits and loses the rest.

#### Examples

Division of two registers with precision 3:

```yaml
  objects:
    - topic: test_state
      state:
        converter: expr.evaluate("R0 / R1", 3)
        registers:
          - register: tcptest.1.2
            register_type: input
          - register: tcptest.1.300
            register_type: input
```

Reading the state of a 32-bit float value (byte order `ABCD`) spanning two registers (R0 = `BA`, R1 = `DC`) with precision 3:

```yaml
  objects:
    - topic: test_state
      state:
        converter: expr.evaluate("flt32bs(R0, R1)", 3)
        register: tcptest.1.2
        register_type: input
        count: 2
```

Writing expression value as 32-bit int (byte order `ABCD`) into two registers (R0=`AB`, R1=`CD`):

```yaml
  objects:
    - topic: test_state
      commands:
      - name: set
          register: tcptest.1.2
          register_type: holding
          count: 2
          converter: expr.evaluate("M0*2/1000", write_as="int32")
```

Writing expression value as float (byte order `ABCD`) into two registers (R0=`DC`, R1=`BA`):

```yaml
  objects:
    - topic: test_state
      commands:
      - name: set
          register: tcptest.1.2
          register_type: holding
          count: 2
          converter: expr.evaluate("M0*2/1000", write_as="flt32bs", low_first=true)
```

Writing multiple return values to separate registers R0, R1, R2:

```yaml
  objects:
    - topic: test_state
      commands:
      - name: set
          register: tcptest.1.2
          register_type: coil
          count: 3
          converter: expr.evaluate("return [M0+1,M0+2,M0+3]")
```

In any case, the number of registers to be written must match the number of values returned by an expression. If a 32bit helper is used, the number of registers must be multiplied by two, and by four for a 64bit helper.

### Adding custom converters

Custom converters can be added by creating a C++ dynamically loaded library with conversion classes. There is a header only libmodmqttconv library that provide base classes for plugin and converter implementations.

Because that library is header only, a plugin carries its own copy of `MqttValue`,
`ModbusRegisters` and the other exchanged types. A plugin built against a different
version of those headers disagrees with modmqttd about their layout, which would
corrupt memory instead of failing cleanly. Every plugin therefore exports an ABI
marker next to its `converter_plugin` symbol, as shown at the end of the example
below. modmqttd reads it first and refuses to load a plugin that reports anything
else, so **rebuild your plugin whenever you upgrade modmqttd** - startup then reports:

```
Converter plugin myplugin.so was built for converter ABI version 1, this modmqttd needs 2. Rebuild the plugin
```

A plugin that predates the marker is refused the same way.

A `ConvException` thrown out of `toMqtt` or `toModbus` is expected and recoverable: modmqttd logs
the topic it belongs to, skips that one object and keeps serving the others. Any other exception is
treated as a bug in the plugin and stops the daemon, so use `ConvException` for anything caused by
register data, a payload or a configuration value.

A converter that cannot work with any register count but its own can call the protected
`requireExpectedRegisterCount(count, "what it converts")`, which throws a `ConvException` naming
both counts. That is what `std.float32` and `std.float64` use; converters that merely prefer a
count, such as `std.int32`, leave the startup warning to do the reporting.

Here is a minimal example of custom conversion plugin:

```C++

#include "libmodmqttconv/converterplugin.hpp"

class MyConverter : public DataConverter {
    public:
        // Called by modmqttd to get coverter arguments
        // for configuration parser and its default values
        virtual ConverterArgs getArgs() const {
            ConverterArgs ret;
            ret.add("shift", ConverterArgType::INT, "0");
            return ret;        
        }

        // Called by modmqttd to set coverter arguments.
        // Default argument values read from getArgs() are passed back
        // if they were not specified in configuration file
        virtual void setArgValues(const ConverterArgValues& args) {
            mShift = args["shift"].as_int();
        };

        // How many registers this converter is designed for. modmqttd warns at
        // startup when the configured count differs. Return 0, the default, if
        // any number of registers will do.
        virtual int getExpectedRegisterCount() const { return 1; }

        // Conversion from modbus registers to MQTT value
        // Used when converter is defined for state topic
        // ModbusRegisters contains one register or as many as
        // configured in unnamed register list.
        virtual MqttValue toMqtt(const ModbusRegisters& data) const {
            int val = data.getValue(0);
            return MqttValue::fromInt(val << mShift);
        }

        // Conversion from MQTT value to modbus register data
        // Used when converter is defined for command topic
        virtual ModbusRegisters toModbus(const MqttValue& value, int registerCount) const {
            // one getter per integer type: getInt16(), getUInt16(), getInt32(),
            // getUInt32(), getInt64(), getUInt64(). Each throws ConvException
            // if the payload does not fit the type.
            int32_t val = value.getInt32();
            ModbusRegisters ret;
            for (int i = 0; i < registerCount; i++) {
              val = val >> mShift;
              ret.prependValue(val);
            }
            return ret;
        }

        virtual ~MyConverter() {}
    private:
      int mShift;
};


class MyPlugin : public ConverterPlugin {
    public:
        // name used in configuration as plugin prefix.
        virtual std::string getName() const { return "myplugin"; }
        virtual DataConverter* getConverter(const std::string& name) {
            if (name == "myconverter")
                return new MyConverter();
            return nullptr;
        }
        virtual ~MyPlugin() {}
};

// modmqttd search for "converter_plugin" C symbol in loaded dll
extern "C" MyPlugin converter_plugin;
MyPlugin converter_plugin;

// modmqttd checks this before it touches anything else in the plugin
extern "C" const int converter_plugin_abi_version = CONVERTER_ABI_VERSION;

```

Compilation on Linux:

```bash
g++ -I<path to mqmgateway source dir> -fPIC -shared myplugin.cpp -o myplugin.so
```

`MyConverter` from this example can be used like this:

```yaml
modmqttd:
  converter_search_path:
    - <myplugin.so dir>
  converter_plugins:
    - myplugin.so
modbus:
  networks:
    - name: tcptest
      address: localhost
      port: 501
mqtt:
  objects:
    - topic: test_topic
    command:
      name: set_val
      register: tcptest.2.12
      register_type: input
      # will use '0' default shift value
      converter: myplugin.myconverter()
    state:
      name: test_val
      register: tcptest.2.12
      register_type: input
      converter: myplugin.myconverter(2)

```

For more examples see libstdconv source code.

## MQTT5 RPC interface

The RPC interface lets an operator read or write **arbitrary** modbus registers on a
running `modmqttd` without changing the configuration file. It is intended for commissioning
and debugging — not for steady-state data flow, which is handled by the polled
`state`/`commands` topics described above.

A request is an MQTT5 request/response exchange: the client publishes a JSON request to
`<client_id>/rpc/modbus_request` and `modmqttd` replies once to the MQTT5 *Response Topic*
set on that request.

### Enabling RPC

RPC is disabled by default. Enable it in the `mqtt` section:

```yaml
mqtt:
  client_id: myclient
  rpc:
    mode: readwrite
  broker:
    host: localhost
```

`mode` is one of:

* `disabled` (default) — no RPC. The broker connection stays MQTT 3.1.1 and nothing changes.
* `read` — register reads are allowed; writes are rejected.
* `readwrite` — register reads and writes are allowed.

`rpc_inf_nan` sets how a read through a converter returns NaN and infinity: `null`, `literal` or
`string`, as described for `mqtt.publish_inf_nan`. When it is not set, replies follow
`mqtt.publish_inf_nan`.

Enabling RPC (`read` or `readwrite`) switches the **whole broker connection to MQTT 5**,
because the request/response exchange relies on MQTT5 properties (Response Topic,
Correlation Data, User Properties). The protocol version is per-connection and backward
compatible, so ordinary MQTT 3.1.1 subscribers of your `state`/`command` topics are
unaffected.

The request topic is always `<client_id>/rpc/modbus_request`, where `<client_id>` is the
`mqtt.client_id` value.

### Request format

The request payload is a JSON object with the following fields:

* **network** (string, required)

  Modbus network name, as defined in `modbus.networks[].name`.

* **slave** (integer, required)

  Modbus slave address.

* **register** (string, required)

  Register number. As elsewhere in the config, a decimal number is 1-based (first register
  is `1`) and a hexadecimal number (`0x...`) is 0-based (first register is `0`).

* **register_type** (string, optional)

  One of `holding` (default), `input`, `coil` or `bit`.

* **count** (integer, optional)

  Number of registers to read, or — for a converter write — the number of registers the
  value occupies. Default `1`. Range `1..125` for `holding`/`input`, `1..2000` for
  `coil`/`bit`.

* **value** (scalar or array, optional)

  Presence makes the request a write; without it the request is a read.

* **converter** (string, optional)

  Converter to apply, e.g. `std.float32()`. Omitted, `""` or `"none"` means raw register
  values.

Writes require `mode: readwrite`, and writes to the read-only `input` and `bit` register
types are rejected.

### Reading registers

A read reply payload is exactly the value a poll of the same register(s) would publish:

* **Raw** (no converter): a single register is a scalar string; several registers
  (`count > 1`) are a JSON array of unsigned 16-bit values.
* **With a converter**: the converter's output string, identical to what the polled `state`
  topic would publish with that converter (see [Data conversion](#data-conversion)). NaN and
  infinity are written as `rpc_inf_nan` sets.

Read holding registers `10` and `11` of slave `1` on network `tcp1` as a 32-bit float:

```json
{"network": "tcp1", "slave": 1, "register": "10", "count": 2, "converter": "std.float32()"}
```

Using `mosquitto_rr` (which sets a Response Topic for you):

```bash
mosquitto_rr -t myclient/rpc/modbus_request -e myclient/rpc/reply \
  -m '{"network":"tcp1","slave":1,"register":"10","count":2,"converter":"std.float32()"}'
```

### Writing registers

A write needs `mode: readwrite`. The reply payload is empty on success.

* **Raw** (no converter): `value` is a single unsigned 16-bit integer, or a JSON array of
  unsigned 16-bit integers (one per register).
* **With a converter**: `value` is a single scalar (number or string) and `count` must be
  the number of registers the converter produces. The converter encodes the value exactly
  as a `command` topic with that converter would (see [Data conversion](#data-conversion)).
  For example `std.float32()` always writes two registers, so a converter write with it
  requires `"count": 2`. A float converter also takes `NaN`, `Infinity` and `-Infinity`, bare
  or quoted; `null` is rejected.

Write `-1.5` as a 32-bit float to holding registers `10` and `11`:

```json
{"network": "tcp1", "slave": 1, "register": "10", "count": 2, "converter": "std.float32()", "value": "-1.5"}
```

### Response and errors

`modmqttd` always replies once to the request's MQTT5 Response Topic, echoing the request's
Correlation Data (if any). Replies are never retained. A request without a Response Topic
cannot be answered and is logged and dropped.

**Non-empty payload means success; empty payload means error.**

On success the payload carries the register value(s):
- **Read** — same scalar/array format as a polled state topic: a bare number string for a
  single register (`"42"`), a JSON array for multiple (`"[10,20]"`). If a converter was
  specified, the converter's string value is returned instead, with NaN and infinity as
  `rpc_inf_nan` sets.
- **Write** — the raw uint16 value(s) that were written, in the same scalar/array format
  (`"77"` for one register, `"[10,20]"` for multiple). The converter is not re-applied on the
  reply; what you get back are the actual register words that were sent to the device. 

On error the payload is empty and an `error` MQTT5 User Property carries the message. Typical
errors include an unknown network, a read-only register type for a write, a write attempted in
`read` mode, an unknown or invalid converter, or a modbus read/write failure.

### Troubleshooting RPC

**No response from `mosquitto_rr`**

If `mosquitto_rr` hangs or times out, the request never reached `modmqttd` or `modmqttd`
did not send a reply. Use `-W <seconds>` to set a client-side deadline:

```bash
mosquitto_rr -h <host> -t myclient/rpc/modbus_request -e myclient/rpc/reply -W 10 \
  -m '{"network":"net1","slave":1,"register":"1"}'
```

Check that:
- The startup log contains `Enabling RPC interface` — if absent, `rpc.mode` is `disabled`.
- The topic prefix matches `mqtt.client_id` in the config exactly.
- `modmqttd` is connected to the same broker as the test client.

**Empty `(null)` response — reading the error message**

`mosquitto_rr` does not display MQTT5 User Properties, so an error reply (empty payload +
`error` property) looks like an empty response with no explanation. To see the `error`
property, subscribe as an MQTT5 client with JSON output format in one terminal:

```bash
mosquitto_sub -h <host> -V mqttv5 -t myclient/rpc/reply -C 1 -W 10 -F '%j'
```

Then publish the request with an explicit Response Topic in another terminal:

```bash
mosquitto_pub -h <host> -t myclient/rpc/modbus_request \
  --property PUBLISH response-topic myclient/rpc/reply \
  -m '{"network":"net1","slave":1,"register":"1"}'
```

A failed request produces output like:

```json
{"topic":"myclient/rpc/reply","payloadlen":0,"properties":{"user-properties":[{"error":"modbus read failed"}]},"payload":null}
```

Common `error` values:

- `network not found: <name>` — the `network` field does not match any network in the config.
- `unknown register_type: <value>` — the `register_type` field is not `holding`, `input`, `coil`, or `bit`.
- `writes are disabled (mode: read)` — a write was attempted but `rpc.mode` is `read`.
- `register_type is read-only` — a write was attempted on `bit` or `input` register type.
- `count out of range [1, 125]` — too many registers requested (limit is 2000 for `coil`/`bit`).
- `modbus read failed` / `modbus write failed` — the Modbus device did not respond or returned an error; check the `modmqttd` log for the libmodbus error detail.

## Multi-device definitions

Multi-device definitions allows setting slave properties or create a single topic for multiple modbus devices of the same type. This greatly reduces the number of configuration sections that differ only by slave address or modbus network name.

### Multi-device MQTT topics

If there are many devices of the same type then a MQTT topic for group of devices can be defined by setting `slave` value to list of modbus slave addresses. Then you have to add either `slave_name` or `slave_address` placeholder in the topic string like this:

```yaml
modbus:
  networks:
    - name: basement
      slaves:
        - address: 1
          name: meter1
        - address: 2
          name: meter2
        [...]
mqtt:
  objects:
    - topic: ${network}/${slave_name}/node_${slave_address}
      slave: 1,2,3,8-9
      network: basement, roof
      state:
        register: 1
```

In the above example 10 registers will be polled, and their values will be published as `/basement/meter1/node_1/state`, `/basement/meter2/node_2/state` and so on.

Slave names are required only if `${slave_name}` placeholder is used.

### Multi device modbus slave definitions.

Address list can be used in `modbus.networks.slaves.address` to define properties for multiple slaves at once:

```yaml
modbus:
  networks:
    - name: basement
      slaves:
        - address: 1,2,3,5-18
          poll_groups:
            - register: 3
              count: 10
            - register: 30
              count: 5
```

A single slave address can be listed in multiple entries like this:

```yaml
modbus:
  networks:
    - name: basement
      slaves:
        - address: 1
          name: meter1
          response_timeout: 50ms
        - address: 2
          name: meter2
        - address: 1,2
          response_timeout: 100ms
          poll_groups:
            - register: 3
              count: 10
```

This example will set response timeout 100ms for both slaves - overriding value for slave1. Two poll groups are defined for reading registers 3-13 for both slaves.
