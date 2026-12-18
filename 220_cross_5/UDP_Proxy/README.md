# UDP_Proxy

UDP_Proxy is a transparent UDP forwarder. It receives datagrams on the input
port and sends every datagram unchanged to `169.254.0.3`. No source filtering,
RTP classification, decoding, or application-level parsing is performed.

Configure `config.ini` next to the executable:

```ini
[Input]
UDP_Port=5016
Video_Relay_Port=5017

[Output]
Address=169.254.0.3
UDP_Port=5016
```

`Output.UDP_Port` is the destination port. `Output.Address` is retained for
configuration compatibility; the executable always uses `169.254.0.3`.
`Input.Video_Relay_Port` is retained for compatibility and is not used.

Build on Linux with Qt 6:

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="$HOME/Qt/6.7.3/gcc_64"
cmake --build build --parallel 4
```
