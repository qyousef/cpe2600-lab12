/// 
//  mandel.c
//  Based on example code found here:
//  https://users.cs.fiu.edu/~cpoellab/teaching/cop4610_fall22/project3.html
//
//  Converted to use jpg instead of BMP and other minor changes
//  
///
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>


#include <pthread.h>


#include "jpegrw.h"

// local routines
static int iteration_to_color( int i, int max );
static int iterations_at_point( double x, double y, int max );
static void compute_image( imgRawImage *img, double xmin, double xmax,
									double ymin, double ymax, int max, int threads );
static void show_help();


static int save_image(double xcenter, double ycenter, double xscale,
                      int image_width, int image_height, int max, const char *outfile, int threads);




typedef struct {
	imgRawImage *img;
	double xmin, xmax, ymin, ymax;
	int max, start_row, end_row;
} ThreadData;

static void *compute_rows(void *arg);




int main( int argc, char *argv[] )
{
	int c; 

	// These are the default configuration values used
	// if no command line arguments are given.
	const char *outfile = "mandel.jpg";
	double xcenter = 0;
	double ycenter = 0;
	double xscale = 4;
	int    image_width = 1000;
	int    image_height = 1000;
	int    max = 1000;


	int    processes = 0;
    int    threads = 1;

	// For each command line argument given,
	// override the appropriate configuration value.


	while((c = getopt(argc,argv,"x:y:s:W:H:m:o:p:t:h"))!=-1) {
		switch(c) 
		{
			case 'x':
				xcenter = atof(optarg);
				break;
			case 'y':
				ycenter = atof(optarg);
				break;
			case 's':
				xscale = atof(optarg);
				break;
			case 'W':
				image_width = atoi(optarg);
				break;
			case 'H':
				image_height = atoi(optarg);
				break;
			case 'm':
				max = atoi(optarg);
				break;
			case 'o':
				outfile = optarg;
				break;


			case 'p':
				processes = atoi(optarg);
				if(processes < 1) {
					fprintf(stderr, "Number of processes must be at least 1\n");
					return 1;
				}
				break;
			
		    case 't':
				threads = atoi(optarg);
				if(threads < 1 || threads > 20) {
					fprintf(stderr, "Number of threads must be between 1 and 20\n");
					return 1;
				}
				break;

			case 'h':
				show_help();
				exit(1);
				break;
		}
	}



	if(processes > 0) {
		int running = 0;
		int failed = 0;
		double scale = xscale;

		for(int frame = 0; frame < 50; frame++) {

			if(running == processes) {
				int status;
				if(wait(&status) == -1 || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
					failed = 1;
				running--;
			}

			pid_t pid = fork();
			if(pid < 0) {
				perror("fork");
				failed = 1;
				break;
			}
			if(pid == 0) {
				char filename[32];
				snprintf(filename, sizeof(filename), "mandel%d.jpg", frame);
				return save_image(xcenter, ycenter, scale, image_width,
				                  image_height, max, filename, threads);
			}
			running++;
			scale *= 0.92; 
		}

		
		while(running > 0) {
			int status;
			if(wait(&status) == -1 || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
				failed = 1;
			running--;
		}
		return failed;
	}



	return save_image(xcenter, ycenter, xscale, image_width,
	                  image_height, max, outfile, threads);
}



static int save_image(double xcenter, double ycenter, double xscale,
                      int image_width, int image_height, int max, const char *outfile, int threads)
{
	double yscale;
	// Calculate y scale based on x scale (settable) and image sizes in X and Y (settable)
	yscale = xscale / image_width * image_height;

	// Display the configuration of the image.
	printf("mandel: x=%lf y=%lf xscale=%lf yscale=%1f max=%d outfile=%s\n",xcenter,ycenter,xscale,yscale,max,outfile);

	// Create a raw image of the appropriate size.
	imgRawImage* img = initRawImage(image_width,image_height);

	// Fill it with a black
	setImageCOLOR(img,0);

	// Compute the Mandelbrot image
	compute_image(img,xcenter-xscale/2,xcenter+xscale/2,ycenter-yscale/2,ycenter+yscale/2,max,threads);

	// Save the image in the stated file.
	int result = storeJpegImageFile(img,outfile);

	// free the mallocs
	freeRawImage(img);

	return result;
}




/*
Return the number of iterations at point x, y
in the Mandelbrot space, up to a maximum of max.
*/

int iterations_at_point( double x, double y, int max )
{
	double x0 = x;
	double y0 = y;

	int iter = 0;

	while( (x*x + y*y <= 4) && iter < max ) {

		double xt = x*x - y*y + x0;
		double yt = 2*x*y + y0;

		x = xt;
		y = yt;

		iter++;
	}

	return iter;
}





static void *compute_rows(void *arg)
{
	ThreadData *data = arg;
	int i,j;

	int width = data->img->width;
	int height = data->img->height;


	for(j=data->start_row;j<data->end_row;j++) {

		for(i=0;i<width;i++) {

			double x = data->xmin + i*(data->xmax-data->xmin)/width;
			double y = data->ymin + j*(data->ymax-data->ymin)/height;

			int iters = iterations_at_point(x,y,data->max);

			setPixelCOLOR(data->img,i,j,iteration_to_color(iters,data->max));
		}
	}
	return NULL;
}









/*
divide image rows across threads, then wait for them all.
*/

void compute_image(imgRawImage* img, double xmin, double xmax, double ymin, double ymax, int max, int threads)
{
	pthread_t workers[20];
	ThreadData data[20];
	int created[20] = {0};
	for(int t = 0; t < threads; t++) {
		data[t] = (ThreadData){img, xmin, xmax, ymin, ymax, max,
		                         t * img->height / threads,
		                         (t + 1) * img->height / threads};
		if(pthread_create(&workers[t], NULL, compute_rows, &data[t]) == 0)
			created[t] = 1;
		else
			compute_rows(&data[t]);
	}
	for(int t = 0; t < threads; t++)
		if(created[t]) pthread_join(workers[t], NULL);
}


/*
Convert a iteration number to a color.
Here, we just scale to gray with a maximum of imax.
Modify this function to make more interesting colors.
*/
int iteration_to_color( int iters, int max )
{
	int color = 0xFFFFFF*iters/(double)max;
	return color;
}


// Show help message
void show_help()
{
	printf("Use: mandel [options]\n");
	printf("Where options are:\n");
	printf("-m <max>    The maximum number of iterations per point. (default=1000)\n");
	printf("-x <coord>  X coordinate of image center point. (default=0)\n");
	printf("-y <coord>  Y coordinate of image center point. (default=0)\n");
	printf("-s <scale>  Scale of the image in Mandlebrot coordinates (X-axis). (default=4)\n");
	printf("-W <pixels> Width of the image in pixels. (default=1000)\n");
	printf("-H <pixels> Height of the image in pixels. (default=1000)\n");
	printf("-o <file>   Set output file. (default=mandel.bmp)\n");


	printf("-p <count>  Generate 50 movie frames using up to count processes.\n");
	printf("-t <count>  Use 1 to 20 threads per image. (default=1)\n"); // Lab 12


	printf("-h          Show this help text.\n");
	printf("\nSome examples are:\n");
	printf("mandel -x -0.5 -y -0.5 -s 0.2\n");
	printf("mandel -x -.38 -y -.665 -s .05 -m 100\n");
	printf("mandel -x 0.286932 -y 0.014287 -s .0005 -m 1000\n\n");
}
