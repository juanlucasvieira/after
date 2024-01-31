#ifndef __ERRORMODEL_H__
#define __ERRORMODEL_H__

#define ErpOfdmRate54Mbps 1
#define ErpOfdmRate24Mbps 2

typedef enum {
	CR_1_2, 
	CR_2_3, 
	CR_3_4,
	CR_5_6
} CodeRate_t;

typedef struct {
	unsigned int dFree;
	unsigned int adFree;
	unsigned int adFreePlusOne;
} t_decodingparams;

typedef struct {
	int channelWidth;
    int constelationSize;
    CodeRate_t codeRate;
    int dataRate;
} t_80211mode;

double YansGetChunkSuccessRate (double snr, int nbits, int channelWidth, int constelationSize, CodeRate_t codeRate, int dataRate);
double GetSuccessRate(double snr, int nbits, int modeId);

#endif
