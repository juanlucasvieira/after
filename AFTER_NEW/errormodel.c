/*
* Based on YansErrorModel.cc of NS-3 source code and paper Lacage, M. and Henderson, T. R "Yet Another Network Simulator"
*/

#include "errormodel.h"
#include "memory.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h> 
#include <string.h>

t_decodingparams * getViterbiDecodingParameters(CodeRate_t codeRate){
    t_decodingparams * params;
    MALLOC(params, sizeof(t_decodingparams));
    if (codeRate == CR_1_2){ //dFree=10 ,adFree=11, adFreePlus1=0
        params->dFree = 10;
        params->adFree = 11;
        params->adFreePlusOne = 0;
    } else if (codeRate == CR_2_3) { //dFree=6 ,adFree=1, adFreePlus1=16
        params->dFree = 6;
        params->adFree = 1;
        params->adFreePlusOne = 16;
    } else if (codeRate == CR_3_4) { //dFree=5 ,adFree=8, adFreePlus1=31
        params->dFree = 5;
        params->adFree = 8;
        params->adFreePlusOne = 31;
    } else if (codeRate == CR_5_6) { //dFree=4 ,adFree=14, adFreePlus1=69
        params->dFree = 4;
        params->adFree = 14;
        params->adFreePlusOne = 69;
    }
    return params;
}

double min(double v1, double v2){
    return (v1 < v2) ? v1 : v2;
}

u_int32_t factorial (u_int32_t k) {
  u_int32_t fact = 1;
  while (k > 0) {
      fact *= k;
      k--;
  }
  return fact;
}

double binomialDist(int k, double p, int n) {
    return factorial (n) / (factorial (k) * factorial (n - k)) * pow(p, (double) (k)) * pow(1 - p, (double) (n - k));
}

//Based on Eq. 12
double calculatePd(double ber, u_int d){
    double pd = 0;
    if ((d % 2) == 0){ //d value is even
        for (int i = d/2 + 1; i < d; i++) {
            pd += binomialDist (i, ber, d);
        }
        pd += 0.5 * binomialDist (d / 2, ber, d);
    } else { // d value is odd
        for (int i = (d+1) / 2; i < d; i++) {
            pd += binomialDist (i, ber, d);
        }
    }
    return pd;
}

//Based on Eq. 6, 7, 8 and 9 and YansErrorModel.cc class of NS-3
double calculateQamBer(double snir, u_int32_t signalSpread, u_int64_t phyRate, int m){
    double EbNo = snir * signalSpread / phyRate;                  // Eq. 9
    double x = erfc(sqrt((1.5 * log2 (m) * EbNo) / ((double) m - 1.0)));     // Eq. 8
    double p = ((1.0 - 1.0 / sqrt (m)) * x);                   // Eq. 7
    double z = 1 - pow ((1 - p), 2);                           // Based on NS3-code (slightly different from Eq. 6)
    double ber = z / log2 (m);
    return ber;                                          
}

double calculateBpskBer(double snir, u_int32_t signalSpread, u_int64_t phyRate){
    double EbNo = snir * signalSpread / phyRate;                  // Eq. 9
    double ber = 0.5 * erfc ( sqrt (EbNo) );                        // Eq. 5
    return ber;
}

double getFecBpskBerOld(double snr, int nbits, u_int32_t signalSpread, u_int64_t phyRate, int constelationSize, t_decodingparams * params){
    double ber = calculateBpskBer(snr, signalSpread, phyRate);
    if (ber == 0) return 1;
    double pdFree = calculatePd(ber, params->dFree);
    double pu = min(params->adFree * pdFree, 1); // Based on Eq. 11
    return pow((1 - pu), nbits); //Eq. 10
}

double getFecBpskBer(double snr, int nbits, u_int32_t signalSpread, u_int64_t phyRate, int constelationSize, int dFree, int adFree){
    double ber = calculateBpskBer(snr, signalSpread, phyRate);
    if (ber == 0) return 1;
    double pdFree = calculatePd(ber, dFree);
    double pu = min(adFree * pdFree, 1); // Based on Eq. 11
    return pow((1 - pu), nbits); //Eq. 10
}

//Based on Eq. 10 and 11 and YansErrorModel.cc class of NS-3
double getFecQamBerOld(double snr, int nbits, u_int32_t signalSpread, u_int64_t phyRate, int constelationSize, t_decodingparams * params){
    double ber = calculateQamBer(snr, signalSpread, phyRate, constelationSize);
    if (ber == 0) return 1;
    double pdFree = calculatePd(ber, params->dFree);
    double pdFreePlusOne = calculatePd(ber, params->dFree + 1);
    double pu = min(params->adFree * pdFree + params->adFreePlusOne * pdFreePlusOne, 1); //Based on Eq. 11
    return pow((1 - pu), nbits); //Eq. 10
}

double getFecQamBer(double snr, int nbits, u_int32_t signalSpread, u_int64_t phyRate, int constelationSize, int dFree, int adFree, int adFreePlusOne){
    double ber = calculateQamBer(snr, signalSpread, phyRate, constelationSize);
    if (ber == 0) return 1;
    double pdFree = calculatePd(ber, dFree);
    double pdFreePlusOne = calculatePd(ber, dFree + 1);
    double pu = min(adFree * pdFree + adFreePlusOne * pdFreePlusOne, 1); //Based on Eq. 11
    return pow((1 - pu), nbits); //Eq. 10
}

double getCodeRateValue(CodeRate_t cr){
    switch(cr){
        case CR_1_2:
            return 1/2.0;
        case CR_2_3:
            return 2/3.0;
        case CR_3_4:
            return 3/4.0;
        case CR_5_6:
            return 5/6.0;
    }
    return 0;
}

/*double YansGetChunkSuccessRateOld (double snr, int nbits, int channelWidth, int constelationSize, CodeRate_t codeRate, int dataRate){
    double successRate;
    u_int32_t signalSpread = channelWidth * 1000000;
    u_int64_t phyRate = dataRate / getCodeRateValue(codeRate);
    t_decodingparams * params = getViterbiDecodingParameters(codeRate);
    if(constelationSize == 2){
        successRate = getFecBpskBer(snr, nbits, signalSpread, phyRate, constelationSize, params);
    } else {
        successRate = getFecQamBer(snr, nbits, signalSpread, phyRate, constelationSize, params);
    }
    free(params);
    return successRate;
}*/

double YansGetChunkSuccessRate (double snr, int nbits, int channelWidth, int constelationSize, CodeRate_t codeRate, int dataRate){
    double successRate;
    u_int32_t signalSpread = channelWidth * 1000000;
    u_int64_t phyRate = dataRate / getCodeRateValue(codeRate);
    unsigned int dFree = 0;
    unsigned int adFree = 0;
    unsigned int adFreePlusOne = 0;
    if (codeRate == CR_1_2){ //dFree=10 ,adFree=11, adFreePlus1=0
        dFree = 10;
        adFree = 11;
        adFreePlusOne = 0;
    } else if (codeRate == CR_2_3) { //dFree=6 ,adFree=1, adFreePlus1=16
        dFree = 6;
        adFree = 1;
        adFreePlusOne = 16;
    } else if (codeRate == CR_3_4) { //dFree=5 ,adFree=8, adFreePlus1=31
        dFree = 5;
        adFree = 8;
        adFreePlusOne = 31;
    } else if (codeRate == CR_5_6) { //dFree=4 ,adFree=14, adFreePlus1=69
        dFree = 4;
        adFree = 14;
        adFreePlusOne = 69;
    }
    if(constelationSize == 2){
        successRate = getFecBpskBer(snr, nbits, signalSpread, phyRate, constelationSize, dFree, adFree);
    } else {
        successRate = getFecQamBer(snr, nbits, signalSpread, phyRate, constelationSize, dFree, adFree, adFreePlusOne);
    }
    //free(params);
    return successRate;
}

double GetChunkSuccessRate (double snr, int nbits, t_80211mode * mode){
    return YansGetChunkSuccessRate(snr, nbits, mode->channelWidth, mode->constelationSize, mode->codeRate, mode->dataRate);
}

double GetChunkSuccessRate2 (double snr, int nbits, int channelWidth, int constelationSize, CodeRate_t codeRate, int dataRate){
    return YansGetChunkSuccessRate(snr, nbits, channelWidth, constelationSize, codeRate, dataRate);
}

void get80211Mode(t_80211mode * mode, int modeId){
    if(modeId == ErpOfdmRate54Mbps){
        mode->channelWidth = 20;
        mode->constelationSize = 64;
        mode->codeRate = CR_3_4;
        mode->dataRate = 54000000; //In bits! 54 Mbps -> 54000000 bits
    } else if(modeId == ErpOfdmRate24Mbps){
        mode->channelWidth = 20;
        mode->constelationSize = 16;
        mode->codeRate = CR_1_2;
        mode->dataRate = 24000000; //In bits! 24 Mbps -> 24000000 bits
    } else {
        printf("Mode not yet implemented!");
        exit(1);
    }
    return;
}

double GetSuccessRate(double snr, int nbits, int modeId){
    t_80211mode * mode;
    MALLOC(mode, sizeof(t_80211mode));
    get80211Mode(mode, modeId);
    double success = GetChunkSuccessRate(snr, nbits, mode);
    free(mode);
    return success;
}

