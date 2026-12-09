# TKN Aufgabe 01 (Uni Project)

## HTTP Webserver in C
A single-threaded HTTP/1.1 server in C built directly on the BSD socket API, no external libraries

## Build and run
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
make -C build
./build/webserver 0.0.0.0 1234
```

## Project Structure
```
├── build
├── test
└── webserver.c
```
## How it works
The Programm sets up the connection state for a new socket connection and handles the connection
between webserver and client via sockets.
The webserver receives HTTP requests and stores them in a buffer. It checks whether the requests are 
valid and sends a response with an HTTP header, such as
```
HTTP/1.1 200 OK
```
If the requests are valid the webserver processes the incoming packets from the client
It checks if the request is malformed or an error occurs during processing and returns and 
counts the number of bytes processed from the packet (so that the buffer does not overflow).
and 
The Webserver also checks whether the connection and data processing were successful or 
an error occurs while receiving data from the socket.

## Guides
To help us understand networking better, we used Beej's Guide to Network Programming Using Internet 
Sockets. We followed the guide closely during implementation. 

## Context 
Developed as part of the Rechnernetze und Verteilte Systeme course at TU-Berlin

