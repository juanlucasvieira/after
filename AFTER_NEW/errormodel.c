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

double SNR_PRECISION = 2; //!< precision for SNR
double TABLED_BASED_ERROR_MODEL_PRECISION = 1e-5; //!< precision for PER

int ERROR_TABLE_BCC_SMALL_FRAME_SIZE = 32;    // reference size (bytes) of small frames for BCC
int ERROR_TABLE_BCC_LARGE_FRAME_SIZE = 1458;  // reference size (bytes) of large frames for BCC
int ERROR_TABLE_LDPC_FRAME_SIZE = 1458;       // reference size (bytes) for LDPC
int ERROR_TABLE_BCC_MAX_NUM_MCS = 9;          // maximum number of MCSs for BCC
int ERROR_TABLE_LDPC_MAX_NUM_MCS = 11;        // maximum number of MCSs for LDPC

int size_threshold = 400;

void freeErrorTable(t_error_table * error_table){
	free(error_table->snr);
	free(error_table->per);
}

t_error_table * initializeTables(int mcs, int ldpc, int size){
  t_error_table * error_table;
  if (ldpc == 0){
    if (size < size_threshold){
      /// AWGN error table for BCC with reference size of 32 bytes
      if(mcs == 0){
        int table_size = 13;
        MALLOC(error_table, sizeof(t_error_table));
        MALLOC(error_table->snr, table_size * sizeof(double));
        MALLOC(error_table->per, table_size * sizeof(double));
        error_table->size = table_size;
        error_table->snr = (double[]) {-3.50000, -3.00000, -2.50000, -2.00000, -1.50000, -1.00000, -0.50000, 0.00000, 0.50000, 1.00000, 1.50000, 2.00000, 2.50000};
        error_table->per = (double[]) {1.00000, 0.99500, 0.94080, 0.82590, 0.58950, 0.30830, 0.12540, 0.03440, 0.00850, 0.00150, 0.00024, 0.00009, 0.00000};
        return NULL;
      } else if (mcs == 6) {
        /*  // MCS-6
        {13.00000, 1.00000}, {13.50000, 0.99010}, {14.00000, 0.96250}, {14.50000, 0.83980},
        {15.00000, 0.68660}, {15.50000, 0.46340}, {16.00000, 0.25200}, {16.50000, 0.11450},
        {17.00000, 0.04610}, {17.50000, 0.01580}, {18.00000, 0.00490}, {18.50000, 0.00160},
        {19.00000, 0.00039}, {19.50000, 0.00011}, {20.00000, 0.00002}, {20.50000, 0.00000},
        */
        int table_size = 16;
        MALLOC(error_table, sizeof(t_error_table));
        MALLOC(error_table->snr, table_size * sizeof(double));
        MALLOC(error_table->per, table_size * sizeof(double));
        error_table->size = table_size;
        
        error_table->snr[0] = 13.00000;
        error_table->snr[1] = 13.50000;
        error_table->snr[2] = 14.00000;
        error_table->snr[3] = 14.50000;
        error_table->snr[4] = 15.00000;
        error_table->snr[5] = 15.50000;
        error_table->snr[6] = 16.00000;
        error_table->snr[7] = 16.50000;
        error_table->snr[8] = 17.00000;
        error_table->snr[9] = 17.50000;
        error_table->snr[10] = 18.00000;
        error_table->snr[11] = 18.50000;
        error_table->snr[12] = 19.00000;
        error_table->snr[13] = 19.50000;
        error_table->snr[14] = 20.00000;
        error_table->snr[15] = 20.50000;

        error_table->per[0] = 1.00000;
        error_table->per[1] = 0.99010;
        error_table->per[2] = 0.96250;
        error_table->per[3] = 0.83980;
        error_table->per[4] = 0.68660;
        error_table->per[5] = 0.46340;
        error_table->per[6] = 0.25200;
        error_table->per[7] = 0.11450;
        error_table->per[8] = 0.04610;
        error_table->per[9] = 0.01580;
        error_table->per[10] = 0.00490;
        error_table->per[11] = 0.00160;
        error_table->per[12] = 0.00039;
        error_table->per[13] = 0.00011;
        error_table->per[14] = 0.00002;
        error_table->per[15] = 0.00000;
        
        return(error_table);
      } else if (mcs == 7) {
        int table_size = 17;
        MALLOC(error_table, sizeof(t_error_table));
        MALLOC(error_table->snr, table_size * sizeof(double));
        MALLOC(error_table->per, table_size * sizeof(double));
        error_table->size = table_size;
        error_table->snr = (double[]) {14.00000, 14.50000, 15.00000, 15.50000, 16.00000, 16.50000, 17.00000, 17.50000, 18.00000, 18.50000, 19.00000, 19.50000, 20.00000, 20.50000, 21.00000, 21.50000, 22.00000};
        error_table->per = (double[]) {1.00000, 0.99700, 0.98330, 0.94260, 0.84830, 0.63470, 0.43770, 0.22260, 0.11110, 0.04400, 0.01730, 0.00530, 0.00190, 0.00052, 0.00016, 0.00004, 0.00000};
        return NULL;
      }
    } else {
      /// AWGN error table for BCC with reference size of 1458 bytes
      if (mcs == 6) {
        /* // MCS-6
        {16.00000, 1.00000}, {16.50000, 0.99500}, {17.00000, 0.87960}, {17.50000, 0.51390},
        {18.00000, 0.20910}, {18.50000, 0.06390}, {19.00000, 0.01860}, {19.50000, 0.00460},
        {20.00000, 0.00130}, {20.50000, 0.00023}, {21.00000, 0.00002}, {21.50000, 0.00000},
        */
        int table_size = 12;
        MALLOC(error_table, sizeof(t_error_table));
        MALLOC(error_table->snr, table_size * sizeof(double));
        MALLOC(error_table->per, table_size * sizeof(double));
        error_table->size = table_size;

        error_table->snr[0] = 16.00000;
        error_table->snr[1] = 16.50000; 
        error_table->snr[2] = 17.00000; 
        error_table->snr[3] = 17.50000; 
        error_table->snr[4] = 18.00000; 
        error_table->snr[5] = 18.50000; 
        error_table->snr[6] = 19.00000; 
        error_table->snr[7] = 19.50000; 
        error_table->snr[8] = 20.00000; 
        error_table->snr[9] = 20.50000; 
        error_table->snr[10] = 21.00000; 
        error_table->snr[11] = 21.50000;

        error_table->per[0] = 1.00000; 
        error_table->per[1] = 0.99500; 
        error_table->per[2] = 0.87960; 
        error_table->per[3] = 0.51390; 
        error_table->per[4] = 0.20910; 
        error_table->per[5] = 0.06390; 
        error_table->per[6] = 0.01860; 
        error_table->per[7] = 0.00460; 
        error_table->per[8] = 0.00130; 
        error_table->per[9] = 0.00023; 
        error_table->per[10] = 0.00002; 
        error_table->per[11] = 0.00000;

        return(error_table);
      } else if (mcs == 7){
        /* // MCS-7
        {17.50000, 1.00000}, {18.00000, 0.97850}, {18.50000, 0.73930}, {19.00000, 0.33750},
        {19.50000, 0.12340}, {20.00000, 0.03550}, {20.50000, 0.01000}, {21.00000, 0.00270},
        {21.50000, 0.00050}, {22.00000, 0.00009}, {22.50000, 0.00001}, {23.00000, 0.00000},
        */ 
        int table_size = 12;
        MALLOC(error_table, sizeof(t_error_table));
        MALLOC(error_table->snr, table_size * sizeof(double));
        MALLOC(error_table->per, table_size * sizeof(double));
        error_table->size = table_size;
        error_table->snr = (double[]) {17.50000, 18.00000, 18.50000, 19.00000, 19.50000, 20.00000, 20.50000, 21.00000, 21.50000, 22.00000, 22.50000, 23.00000};
        error_table->per = (double[]) {1.00000, 0.97850, 0.73930, 0.33750, 0.12340, 0.03550, 0.01000, 0.00270, 0.00050, 0.00009, 0.00001, 0.00000};
        return NULL;
      }
    }
  } else {
    /// AWGN error table for LDPC with reference size of 1458 bytes
    if (mcs == 6) {
      /*  // MCS-6
      {15.50000, 1.00000}, {15.75000, 0.98140}, {16.00000, 0.73930}, {16.25000, 0.33110},
      {16.50000, 0.08150}, {16.75000, 0.01620}, {17.00000, 0.00270}, {17.25000, 0.00052},
      {17.50000, 0.00005}, {17.75000, 0.00003}, {18.00000, 0.00000},
      */
      int table_size = 11;
      MALLOC(error_table, sizeof(t_error_table));
      MALLOC(error_table->snr, table_size * sizeof(double));
      MALLOC(error_table->per, table_size * sizeof(double));
      error_table->size = table_size;
      error_table->snr = (double[]) {15.50000, 15.75000, 16.00000, 16.25000, 16.50000, 16.75000, 17.00000, 17.25000, 17.50000, 17.75000, 18.00000};
      error_table->per = (double[]) {1.00000, 0.98140, 0.73930, 0.33110, 0.08150, 0.01620, 0.00270, 0.00052, 0.00005, 0.00003, 0.00000};   
      return NULL;
    } else if(mcs == 7){
      /* // MCS-7
      {17.00000, 1.00000}, {17.25000, 0.97750}, {17.50000, 0.73980}, {17.75000, 0.33190},
      {18.00000, 0.09640}, {18.25000, 0.02180}, {18.50000, 0.00470}, {18.75000, 0.00087},
      {19.00000, 0.00018}, {19.25000, 0.00003}, {19.50000, 0.00000},
      */
      int table_size = 11;
      MALLOC(error_table, sizeof(t_error_table));
      MALLOC(error_table->snr, table_size * sizeof(double));
      MALLOC(error_table->per, table_size * sizeof(double));
      error_table->size = table_size;
      error_table->snr = (double[]) {17.00000, 17.25000, 17.50000, 17.75000, 18.00000, 18.25000, 18.50000, 18.75000, 19.00000, 19.25000, 19.50000};
      error_table->per = (double[]) {1.00000, 0.97750, 0.73980, 0.33190, 0.09640, 0.02180, 0.00470, 0.00087, 0.00018, 0.00003, 0.00000};   
      return NULL;
    }
  }
  return NULL;
}

/*/// AWGN error table for BCC with reference size of 32 bytes
static const SnrPerTable AwgnErrorTableBcc32 [ERROR_TABLE_BCC_MAX_NUM_MCS + 1] = {
  // MCS-0
  {
    {-3.50000, 1.00000}, {-3.00000, 0.99500}, {-2.50000, 0.94080}, {-2.00000, 0.82590},
    {-1.50000, 0.58950}, {-1.00000, 0.30830}, {-0.50000, 0.12540}, {0.00000, 0.03440},
    {0.50000, 0.00850}, {1.00000, 0.00150}, {1.50000, 0.00024}, {2.00000, 0.00009},
    {2.50000, 0.00000},
  },
  // MCS-1
  {
    {-0.50000, 1.00000}, {0.00000, 0.99210}, {0.50000, 0.96710}, {1.00000, 0.83490},
    {1.50000, 0.58740}, {2.00000, 0.31690}, {2.50000, 0.11820}, {3.00000, 0.03640},
    {3.50000, 0.00850}, {4.00000, 0.00160}, {4.50000, 0.00026}, {5.00000, 0.00003},
    {5.50000, 0.00000},
  },
  // MCS-2
  {
    {2.00000, 1.00000}, {2.50000, 0.99400}, {3.00000, 0.95880}, {3.50000, 0.85120},
    {4.00000, 0.59900}, {4.50000, 0.31250}, {5.00000, 0.11710}, {5.50000, 0.03390},
    {6.00000, 0.00780}, {6.50000, 0.00160}, {7.00000, 0.00028}, {7.50000, 0.00008},
    {8.00000, 0.00000},
  },
  // MCS-3
  {
    {4.00000, 1.00000}, {4.50000, 0.99900}, {5.00000, 0.99800}, {5.50000, 0.96900},
    {6.00000, 0.88430}, {6.50000, 0.74090}, {7.00000, 0.46510}, {7.50000, 0.25710},
    {8.00000, 0.10800}, {8.50000, 0.03810}, {9.00000, 0.01190}, {9.50000, 0.00320},
    {10.00000, 0.00076}, {10.50000, 0.00017}, {11.00000, 0.00003}, {11.50000, 0.00000},
  },
  // MCS-4
  {
    {8.00000, 1.00000}, {8.50000, 0.99900}, {9.00000, 0.94790}, {9.50000, 0.79890},
    {10.00000, 0.59230}, {10.50000, 0.33700}, {11.00000, 0.15720}, {11.50000, 0.05420},
    {12.00000, 0.01580}, {12.50000, 0.00400}, {13.00000, 0.00110}, {13.50000, 0.00027},
    {14.00000, 0.00009}, {14.50000, 0.00000},
  },
  // MCS-5
  {
    {11.50000, 1.00000}, {12.00000, 0.99800}, {12.50000, 0.96530}, {13.00000, 0.89700},
    {13.50000, 0.73010}, {14.00000, 0.52570}, {14.50000, 0.30580}, {15.00000, 0.15750},
    {15.50000, 0.06460}, {16.00000, 0.02410}, {16.50000, 0.00790}, {17.00000, 0.00230},
    {17.50000, 0.00069}, {18.00000, 0.00018}, {18.50000, 0.00004}, {19.00000, 0.00002},
    {19.50000, 0.00000},
  },
  // MCS-6
  {
    {13.00000, 1.00000}, {13.50000, 0.99010}, {14.00000, 0.96250}, {14.50000, 0.83980},
    {15.00000, 0.68660}, {15.50000, 0.46340}, {16.00000, 0.25200}, {16.50000, 0.11450},
    {17.00000, 0.04610}, {17.50000, 0.01580}, {18.00000, 0.00490}, {18.50000, 0.00160},
    {19.00000, 0.00039}, {19.50000, 0.00011}, {20.00000, 0.00002}, {20.50000, 0.00000},
  },
  // MCS-7
  {
    {14.00000, 1.00000}, {14.50000, 0.99700}, {15.00000, 0.98330}, {15.50000, 0.94260},
    {16.00000, 0.84830}, {16.50000, 0.63470}, {17.00000, 0.43770}, {17.50000, 0.22260},
    {18.00000, 0.11110}, {18.50000, 0.04400}, {19.00000, 0.01730}, {19.50000, 0.00530},
    {20.00000, 0.00190}, {20.50000, 0.00052}, {21.00000, 0.00016}, {21.50000, 0.00004},
    {22.00000, 0.00000},
  },
  // MCS-8
  {
    {17.50000, 1.00000}, {18.00000, 0.99600}, {18.50000, 0.98040}, {19.00000, 0.92860},
    {19.50000, 0.82250}, {20.00000, 0.67500}, {20.50000, 0.44140}, {21.00000, 0.26660},
    {21.50000, 0.13380}, {22.00000, 0.05950}, {22.50000, 0.02450}, {23.00000, 0.00910},
    {23.50000, 0.00320}, {24.00000, 0.00098}, {24.50000, 0.00033}, {25.00000, 0.00014},
    {25.50000, 0.00004}, {26.00000, 0.00000},
  },
  // MCS-9
  {
    {19.00000, 1.00000}, {19.50000, 0.99800}, {20.00000, 0.98910}, {20.50000, 0.95970},
    {21.00000, 0.87500}, {21.50000, 0.73170}, {22.00000, 0.51540}, {22.50000, 0.30380},
    {23.00000, 0.15240}, {23.50000, 0.06340}, {24.00000, 0.02470}, {24.50000, 0.00850},
    {25.00000, 0.00290}, {25.50000, 0.00100}, {26.00000, 0.00017}, {26.50000, 0.00014},
    {27.00000, 0.00002}, {27.50000, 0.00000},
  },
};

/// AWGN error table for BCC with reference size of 1458 bytes
static const SnrPerTable AwgnErrorTableBcc1458 [ERROR_TABLE_BCC_MAX_NUM_MCS + 1] = {
  // MCS-0
  {
    {-1.00000, 1.00000}, {-0.50000, 0.99400}, {0.00000, 0.81850}, {0.50000, 0.29080},
    {1.00000, 0.06630}, {1.50000, 0.01120}, {2.00000, 0.00150}, {2.50000, 0.00015},
    {3.00000, 0.00001}, {3.50000, 0.00000},
  },
  // MCS-1
  {
    {2.00000, 1.00000}, {2.50000, 0.99700}, {3.00000, 0.79440}, {3.50000, 0.30080},
    {4.00000, 0.07280}, {4.50000, 0.01200}, {5.00000, 0.00150}, {5.50000, 0.00023},
    {6.00000, 0.00000},
  },
  // MCS-2
  {
    {4.50000, 1.00000}, {5.00000, 0.99800}, {5.50000, 0.75780}, {6.00000, 0.30100},
    {6.50000, 0.06760}, {7.00000, 0.01220}, {7.50000, 0.00230}, {8.00000, 0.00035},
    {8.50000, 0.00004}, {9.00000, 0.00000},
  },
  // MCS-3
  {
    {7.50000, 1.00000}, {8.00000, 0.99400}, {8.50000, 0.84050}, {9.00000, 0.43410},
    {9.50000, 0.14190}, {10.00000, 0.03740}, {10.50000, 0.00860}, {11.00000, 0.00190},
    {11.50000, 0.00036}, {12.00000, 0.00005}, {12.50000, 0.00000},
  },
  // MCS-4
  {
    {11.00000, 1.00000}, {11.50000, 0.92690}, {12.00000, 0.51390}, {12.50000, 0.18260},
    {13.00000, 0.04650}, {13.50000, 0.01100}, {14.00000, 0.00260}, {14.50000, 0.00041},
    {15.00000, 0.00010}, {15.50000, 0.00000},
  },
  // MCS-5
  {
    {14.50000, 1.00000}, {15.00000, 0.99900}, {15.50000, 0.94790}, {16.00000, 0.66250},
    {16.50000, 0.29780}, {17.00000, 0.10580}, {17.50000, 0.03340}, {18.00000, 0.00910},
    {18.50000, 0.00230}, {19.00000, 0.00064}, {19.50000, 0.00017}, {20.00000, 0.00002},
    {20.50000, 0.00000},
  },
  // MCS-6
  {
    {16.00000, 1.00000}, {16.50000, 0.99500}, {17.00000, 0.87960}, {17.50000, 0.51390},
    {18.00000, 0.20910}, {18.50000, 0.06390}, {19.00000, 0.01860}, {19.50000, 0.00460},
    {20.00000, 0.00130}, {20.50000, 0.00023}, {21.00000, 0.00002}, {21.50000, 0.00000},
  },
  // MCS-7
  {
    {17.50000, 1.00000}, {18.00000, 0.97850}, {18.50000, 0.73930}, {19.00000, 0.33750},
    {19.50000, 0.12340}, {20.00000, 0.03550}, {20.50000, 0.01000}, {21.00000, 0.00270},
    {21.50000, 0.00050}, {22.00000, 0.00009}, {22.50000, 0.00001}, {23.00000, 0.00000},
  },
  // MCS-8
  {
    {21.00000, 1.00000}, {21.50000, 0.99800}, {22.00000, 0.93990}, {22.50000, 0.67090},
    {23.00000, 0.35250}, {23.50000, 0.13760}, {24.00000, 0.04750}, {24.50000, 0.01540},
    {25.00000, 0.00520}, {25.50000, 0.00150}, {26.00000, 0.00036}, {26.50000, 0.00007},
    {27.00000, 0.00000},
  },
  // MCS-9
  {
    {22.50000, 1.00000}, {23.00000, 0.99900}, {23.50000, 0.95060}, {24.00000, 0.68470},
    {24.50000, 0.32610}, {25.00000, 0.12480}, {25.50000, 0.04090}, {26.00000, 0.01300},
    {26.50000, 0.00360}, {27.00000, 0.00082}, {27.50000, 0.00010}, {28.00000, 0.00002},
    {28.50000, 0.00001}, {29.00000, 0.00000},
  },
};

/// AWGN error table for LDPC with reference size of 1458 bytes
static const SnrPerTable AwgnErrorTableLdpc1458 [ERROR_TABLE_LDPC_MAX_NUM_MCS + 1] = {
  // MCS-0
  {
    {-1.50000, 1.00000}, {-1.25000, 0.97950}, {-1.00000, 0.60480}, {-0.75000, 0.17050},
    {-0.50000, 0.03320}, {-0.25000, 0.00530}, {0.00000, 0.00085}, {0.25000, 0.00022},
    {0.50000, 0.00004}, {0.75000, 0.00000},
  },
  // MCS-1
  {
    {1.50000, 1.00000}, {1.75000, 0.97470}, {2.00000, 0.62330}, {2.25000, 0.18590},
    {2.50000, 0.03400}, {2.75000, 0.00550}, {3.00000, 0.00083}, {3.25000, 0.00015},
    {3.50000, 0.00003}, {3.75000, 0.00000},
  },
  // MCS-2
  {
    {4.00000, 1.00000}, {4.25000, 0.98720}, {4.50000, 0.62560}, {4.75000, 0.15800},
    {5.00000, 0.02090}, {5.25000, 0.00250}, {5.50000, 0.00034}, {5.75000, 0.00003},
    {6.00000, 0.00000},
  },
  // MCS-3
  {
    {6.75000, 1.00000}, {7.00000, 0.99800}, {7.25000, 0.94340}, {7.50000, 0.57890},
    {7.75000, 0.20640}, {8.00000, 0.04840}, {8.25000, 0.00930}, {8.50000, 0.00180},
    {8.75000, 0.00040}, {9.00000, 0.00011}, {9.25000, 0.00002}, {9.50000, 0.00000},
  },
  // MCS-4
  {
    {10.00000, 1.00000}, {10.25000, 0.99310}, {10.50000, 0.70890}, {10.75000, 0.24720},
    {11.00000, 0.04700}, {11.25000, 0.00590}, {11.50000, 0.00091}, {11.75000, 0.00016},
    {12.00000, 0.00003}, {12.25000, 0.00000}
  },
  // MCS-5
  {
    {14.00000, 1.00000}, {14.25000, 0.99700}, {14.50000, 0.91830}, {14.75000, 0.53790},
    {15.00000, 0.16610}, {15.25000, 0.03690}, {15.50000, 0.00650}, {15.75000, 0.00100},
    {16.00000, 0.00031}, {16.25000, 0.00005}, {16.50000, 0.00000},
  },
  // MCS-6
  {
    {15.50000, 1.00000}, {15.75000, 0.98140}, {16.00000, 0.73930}, {16.25000, 0.33110},
    {16.50000, 0.08150}, {16.75000, 0.01620}, {17.00000, 0.00270}, {17.25000, 0.00052},
    {17.50000, 0.00005}, {17.75000, 0.00003}, {18.00000, 0.00000},
  },
  // MCS-7
  {
    {17.00000, 1.00000}, {17.25000, 0.97750}, {17.50000, 0.73980}, {17.75000, 0.33190},
    {18.00000, 0.09640}, {18.25000, 0.02180}, {18.50000, 0.00470}, {18.75000, 0.00087},
    {19.00000, 0.00018}, {19.25000, 0.00003}, {19.50000, 0.00000},
  },
  // MCS-8
  {
    {20.50000, 1.00000}, {20.75000, 0.99500}, {21.00000, 0.89700}, {21.25000, 0.56270},
    {21.50000, 0.20920}, {21.75000, 0.05600}, {22.00000, 0.01170}, {22.25000, 0.00250},
    {22.50000, 0.00038}, {22.75000, 0.00013}, {23.00000, 0.00004}, {23.25000, 0.00001},
    {23.50000, 0.00000},
  },
  // MCS-9
  {
    {22.25000, 1.00000}, {22.50000, 0.99900}, {22.75000, 0.94080}, {23.00000, 0.63600},
    {23.25000, 0.27190}, {23.50000, 0.08700}, {23.75000, 0.02210}, {24.00000, 0.00500},
    {24.25000, 0.00110}, {24.50000, 0.00032}, {24.75000, 0.00004}, {25.00000, 0.00000},
  },
  // MCS-10
  {
    {25.75000, 1.00000}, {26.00000, 0.94970}, {26.25000, 0.68660}, {26.50000, 0.32940},
    {26.75000, 0.11620}, {27.00000, 0.03440}, {27.25000, 0.00880}, {27.50000, 0.00210},
    {27.75000, 0.00054}, {28.00000, 0.00009}, {28.25000, 0.00002}, {28.50000, 0.00000},
  },
  // MCS-11
  {
    {27.75000, 1.00000}, {28.00000, 0.94880}, {28.25000, 0.75260}, {28.50000, 0.40230},
    {28.75000, 0.16210}, {29.00000, 0.05150}, {29.25000, 0.01310}, {29.50000, 0.00360},
    {29.75000, 0.00100}, {30.00000, 0.00022}, {30.25000, 0.00006}, {30.50000, 0.00000},
  },
};*/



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
  if(USE_TABLE_BASED_MODEL){
    return TableBasedGetChunkSuccessRate(mode, snr, nbits);
  } else {
    return YansGetChunkSuccessRate(snr, nbits, mode->channelWidth, mode->constelationSize, mode->codeRate, mode->dataRate);
  }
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
        mode->modulationClass = ERP_OFDM_CLASS;
        mode->mcs_value = -1;
    } else if(modeId == ErpOfdmRate24Mbps){
        mode->channelWidth = 20;
        mode->constelationSize = 16;
        mode->codeRate = CR_1_2;
        mode->dataRate = 24000000; //In bits! 24 Mbps -> 24000000 bits
        mode->modulationClass = ERP_OFDM_CLASS;
        mode->mcs_value = -1;
    } else if (modeId == HtMcs6_20mhz) {
        mode->channelWidth = 20;
        mode->constelationSize = 64;
        mode->codeRate = CR_3_4;
        mode->dataRate = 58500000;
        mode->modulationClass = HT_CLASS;
        mode->mcs_value = 6;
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

int GetMcsForMode (t_80211mode * mode) {
  int mcs = -1;
  if (mode->modulationClass == OFDM_CLASS || mode->modulationClass == ERP_OFDM_CLASS) {
    if (mode->constelationSize == 2) {
      if (mode->codeRate == CR_1_2) {
        mcs = 0;
      }
      if (mode->codeRate == CR_3_4) {
        mcs = 1;
      }
    } else if (mode->constelationSize == 4) {
      if (mode->codeRate == CR_1_2) {
          mcs = 2;
      } else if (mode->codeRate == CR_3_4) {
          mcs = 3;
      }
    } else if (mode->constelationSize == 16) {
      if (mode->codeRate == CR_1_2) {
        mcs = 4;
      } else if (mode->codeRate == CR_3_4) {
        mcs = 5;
      }
    } else if (mode->constelationSize == 64) {
      if (mode->codeRate == CR_2_3) {
        mcs = 6;
      } else if (mode->codeRate == CR_3_4) {
        mcs = 7;
      }
    }
  } else if (mode->modulationClass >= HT_CLASS) {
      mcs = mode->mcs_value;
  }
  return mcs;
}

double RatioToDb (double ratio) {
  return 10.0 * log10(ratio);
}

double RoundSnr (double snr, double precision) {
  //printf("Precision:%lf\n", precision);
  double multiplier = round(pow(10.0, precision));
  //printf("%lf\n", snr * multiplier + 0.5);
  return floor(snr * multiplier + 0.5) / multiplier;
}

double TableBasedGetChunkSuccessRate (t_80211mode * mode, double snr, int nbits) {
  
  int size = ((nbits / 8) > 1 ? (nbits / 8) : 1);
  double roundedSnr = RoundSnr(RatioToDb (snr), SNR_PRECISION);
  int mcs = GetMcsForMode (mode);
  int ldpc = USE_LDPC;

  double per;

  // HT: for mcs greater than 7, use 0 - 7 curves for data rate
  if (mode->modulationClass == HT_CLASS){
    mcs = mcs % 8;
  }

  //Fallback to Yans
  if (mcs > (ldpc ? ERROR_TABLE_LDPC_MAX_NUM_MCS : ERROR_TABLE_BCC_MAX_NUM_MCS)) {
      return GetChunkSuccessRate(snr, nbits, mode);
  }

  t_error_table * error_table = initializeTables(mcs, ldpc, size);

  if (error_table == NULL){
    printf("Error initializing tables, mode might not be implemented yet.");
    exit(1);
  }

  int found_exact_value = 0;

  for (int i = 0; i < error_table->size; i++){
    if(error_table->snr[i] == roundedSnr){
      per = error_table->per[i];
      found_exact_value = 1;
      break;
    }
  }
  if (found_exact_value == 0){
    double minSnr = error_table->snr[0];
    double maxSnr = error_table->snr[(error_table->size - 1)];

    if (roundedSnr < minSnr) {
      per = 1.0;
    } else if (roundedSnr > maxSnr) {
      per = 0.0;
    } else {
      double a = 0.0, b = 0.0, previousSnr = 0.0, nextSnr = 0.0;
      for (int i = 0; i < error_table->size; i++){
        if (error_table->snr[i] < roundedSnr) {
          previousSnr = error_table->snr[i];
          a = error_table->per[i];
        } else {
          nextSnr = error_table->snr[i];
          b = error_table->per[i];
          break;
        }
      }
      per = a + (roundedSnr - previousSnr) * (b - a) / (nextSnr - previousSnr);
    }
  }

  int tableSize = (ldpc ? ERROR_TABLE_LDPC_FRAME_SIZE : (size < size_threshold ? ERROR_TABLE_BCC_SMALL_FRAME_SIZE : ERROR_TABLE_BCC_LARGE_FRAME_SIZE));
  if (size != tableSize) {
    // From IEEE document 11-14/0803r1 (Packet Length for Box 0 Calibration)
    per = (1.0 - pow((1 - per), ((double)  size / tableSize)));
  }

  if (per < TABLED_BASED_ERROR_MODEL_PRECISION) {
    per = 0.0;
  }

  freeErrorTable(error_table);
  free(error_table);

  return 1.0 - per;
}

