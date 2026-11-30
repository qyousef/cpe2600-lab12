# CPE 2600 - Lab 12: MultiThreading

**Name:** Yousef Qamhia  
**Course:** CPE 2600 - Systems Programming  
**Section:** 111

## Description

This lab adds multithreading to the Mandelbrot program. The `-t` option controls how many threads calculate each image, while `-p` controls how many images are generated at the same time.


## Implementation

The program uses `pthread_create()` to divide an image into separate row ranges. Each thread calculates its assigned rows, and `pthread_join()` waits for the threads before the image is saved. The program still generates 50 images when `-p` is used.


## Running

```bash
make
time ./mandel -p 5 -t 2 -x -0.7435 -y 0.1314 -s 0.5
```
This example runs up to 5 processes with 2 threads per image.

To create and play the movie:

```bash
ffmpeg -i mandel%d.jpg mandel.mpg

ffplay mandel.mpg
```



## Runtime Results

![Runtime Graph](runtime.png)

## Discussion

Using more processes generally reduced runtime, but improvements became smaller as the number increased due to CPU limitations and overhead. Around ~14 processes performance didn't vary a lot. 



