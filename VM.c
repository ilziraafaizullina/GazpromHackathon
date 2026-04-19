#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

#define MAX_SENSORS 21
#define WINDOW 10
#define MAX_LINE 4096
#define MAX_COLS 64

// ===== FEATURES =====
typedef enum {
    SLOPE,
    STD,
    RANGE,
    DIFF_LAST,
    MAD
} FeatureType;

// ===== CONFIG =====
typedef struct {
    char name[128];
    FeatureType feature;
    float min_val;
    float max_val;
} SensorConfig;

// ===== STATE (ring buffer) =====
typedef struct {
    float buf[WINDOW];
    int head;
    int count;
} SensorState;

// ===== CONFIG (заполнено) =====
SensorConfig configs[MAX_SENSORS] = {

{"T1", SLOPE, -5, 5},
{"T2", SLOPE, -5, 5},
{"T3", SLOPE, -5, 5},
{"T4", SLOPE, -1.25, 1.25},
{"T5", MAD, 0, 3},
{"T6", SLOPE, -3, 3},

{"P1", RANGE, 0, 10},
{"P2", RANGE, 0, 8},
{"P3", RANGE, 0, 12},
{"P4", RANGE, 0, 12},
{"P5", RANGE, 0, 15},
{"P6", RANGE, 0, 20},

{"V1", STD, 0, 5},
{"V2", STD, 0, 5},

{"A1", STD, 0, 3},
{"A2", STD, 0, 3},
{"A3", STD, 0, 3},

{"N1", DIFF_LAST, -5, 5},
{"N2", DIFF_LAST, -5, 5},
{"N3", DIFF_LAST, -5, 5},
{"N4", DIFF_LAST, -5, 5}
};

SensorState states[MAX_SENSORS];

// ===== PARSE =====
int parse(char *line, float *vals){
    int c=0;
    char *t=strtok(line,",");
    while(t){
        vals[c++]=atof(t);
        t=strtok(NULL,",");
    }
    return c;
}

// ===== GET INDEX (кольцевой буфер) =====
int idx(int head, int offset){
    int i = head - offset;
    if(i < 0) i += WINDOW;
    return i;
}

// ===== FEATURES =====
float compute_mean(SensorState *s){
    float sum=0;
    for(int i=0;i<s->count;i++) sum+=s->buf[i];
    return sum/s->count;
}

float compute_std(SensorState *s){
    float m=compute_mean(s);
    float sum=0;
    for(int i=0;i<s->count;i++){
        float d=s->buf[i]-m;
        sum+=d*d;
    }
    return sqrt(sum/s->count);
}

float compute_range(SensorState *s){
    float min=s->buf[0], max=s->buf[0];
    for(int i=1;i<s->count;i++){
        if(s->buf[i]<min) min=s->buf[i];
        if(s->buf[i]>max) max=s->buf[i];
    }
    return max-min;
}

float compute_slope(SensorState *s){
    int first = idx(s->head, s->count);
    int last  = idx(s->head, 1);
    return (s->buf[last] - s->buf[first]) / s->count;
}

float compute_diff_last(SensorState *s){
    int last = idx(s->head, 1);
    int prev = idx(s->head, 2);
    return s->buf[last] - s->buf[prev];
}

float compute_mad(SensorState *s){
    float m=compute_mean(s);
    float sum=0;
    for(int i=0;i<s->count;i++){
        sum+=fabs(s->buf[i]-m);
    }
    return sum/s->count;
}

// ===== MAIN =====
int main(int argc, char **argv){

    if(argc<2){
        printf("usage: app file.csv\n");
        return 1;
    }

    FILE *in=fopen(argv[1],"r");
    if(!in){
        printf("file error\n");
        return 1;
    }

    FILE *outs[MAX_SENSORS];
    char fname[256];

    for(int i=0;i<MAX_SENSORS;i++){
        sprintf(fname,"%s.csv",configs[i].name);
        outs[i]=fopen(fname,"w");
    }

    char line[MAX_LINE];

    // skip header
    fgets(line,MAX_LINE,in);

    while(fgets(line,MAX_LINE,in)){

        float vals[MAX_COLS];
        parse(line,vals);

        float ts = vals[0];

        for(int i=0;i<MAX_SENSORS;i++){

            float v = vals[i+1];
            SensorState *s = &states[i];

            // update ring buffer
            s->buf[s->head] = v;
            s->head = (s->head + 1) % WINDOW;
            if(s->count < WINDOW) s->count++;

            int result = 1;

            if(s->count == WINDOW){

                float f = 0;

                switch(configs[i].feature){
                    case STD: f = compute_std(s); break;
                    case RANGE: f = compute_range(s); break;
                    case SLOPE: f = compute_slope(s); break;
                    case DIFF_LAST: f = compute_diff_last(s); break;
                    case MAD: f = compute_mad(s); break;
                }

                if(f < configs[i].min_val || f > configs[i].max_val){
                    result = 0;
                }
            }

            fprintf(outs[i], "%f,%f,%d\n", ts, v, result);
        }
    }

    fclose(in);
    for(int i=0;i<MAX_SENSORS;i++) fclose(outs[i]);

    printf("done\n");
    return 0;
}