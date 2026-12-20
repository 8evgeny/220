# UDP_Proxy

UDP_Proxy is a transparent UDP forwarder. It receives datagrams on the input
port and sends every datagram unchanged to the configured output address and
port. No source filtering, RTP classification, decoding, or application-level
parsing is performed.

When the proxy stops, it prints the number of successfully forwarded video
packets and other packets. A video packet is identified by the raw video
protocol type `0x0300` in the second little-endian 16-bit field.

Configure `config.ini` next to the executable:

```ini
[Input]
UDP_Port=5016

[Output]
Address=169.254.0.3
UDP_Port=5016
```

Build on Linux with Qt 6:

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="$HOME/Qt/6.7.3/gcc_64"
cmake --build build --parallel 4
```
