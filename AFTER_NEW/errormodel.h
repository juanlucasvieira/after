#ifndef __ERRORMODEL_H__
#define __ERRORMODEL_H__

#define USE_LDPC 0
#define USE_TABLE_BASED_MODEL 1

#define ErpOfdmRate54Mbps 1
#define ErpOfdmRate24Mbps 2
#define HtMcs6_20mhz 16

#define OFDM_CLASS 1
#define ERP_OFDM_CLASS 2
#define HT_CLASS 3

typedef enum {
	CR_1_2, 
	CR_2_3, 
	CR_3_4,
	CR_5_6
} CodeRate_t;

typedef struct {
	double * snr;
	double * per;
	int size;
} t_error_table;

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
	int modulationClass;
	int mcs_value;
} t_80211mode;

double YansGetChunkSuccessRate (double snr, int nbits, int channelWidth, int constelationSize, CodeRate_t codeRate, int dataRate);
double TableBasedGetChunkSuccessRate (t_80211mode * mode, double snr, int nbits);
double GetSuccessRate(double snr, int nbits, int modeId);

#endif
