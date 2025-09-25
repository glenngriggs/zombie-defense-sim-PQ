## Zombie Defense Simulator

A priority-queue–driven zombie survival simulator with optional verbose logs, running median of zombie lifetimes, and end-of-game statistics.

## Features
- Random + named zombie generation using a Mersenne Twister RNG wrapper. 
- Spawn rounds parsed once, then simulated round-by-round. 
- Targeting via a priority queue ordered by:
  1) lowest ETA (distance/speed), 2) lower health, 3) lexicographically smaller name. 
- Running **median** of zombie lifetimes using two heaps (max-heap left, min-heap right). 
- `--statistics N` prints first/last N kills, plus most/least active zombies. 

## Build
```bash
g++ -std=c++20 -O2 -Wall -Wextra -pedantic zombbb.cpp P2random.cpp -o zombies
