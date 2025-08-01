# ⚡ Low-Latency TCP Echo Server in C

A blazing-fast, minimal TCP Echo Server written in C for ultra-low latency network communication.  
Built for learning, benchmarking, and real-time networking experiments.

---

## 📚 Table of Contents

- [Features](#features)
- [Requirements](#requirements)
- [Build Instructions](#build-instructions)
- [Usage](#usage)
- [Testing with netcat](#testing-with-netcat)
- [Performance](#performance)
- [Folder Structure](#folder-structure)
- [License](#license)

---

## 🚀 Features

- ⚡ Low-latency message roundtrip
- 💡 Simple & readable C code
- 🧪 Ideal for networking experiments
- 🔁 Reusable socket with `SO_REUSEADDR`
- 🧱 Easy to extend (threading, epoll, TLS...)

---

## 📦 Requirements

- GCC or Clang
- Linux-based system (tested on Ubuntu 20.04+)
- Make

---

## 🔧 Build Instructions

```bash
git clone https://github.com/yourusername/low-latency-tcp-echo-server-c.git
cd low-latency-tcp-echo-server-c
make
