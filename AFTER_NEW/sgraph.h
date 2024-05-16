#ifndef __SGRAPH_H__
#define __SGRAPH_H__

#define _ISOC99_SOURCE

#include <math.h>

#include "list.h"
#include "set.h"
#include "array.h"
#include "graph.h"

#include <stdint.h>

//#define USE_AMPDU_BASED_MODEL 1
#define SIFS 16
#define DIFS 34
#define PHY 36
#define BLOCK_ACK 32
//#define AMPDU_MAX_SIZE 65535 //.11n
#define AMPDU_MAX_SIZE 1048575 //.11ac
#define PPDU_MAX_DURATION 5400

#ifdef USE_INT_WEIGHT
	//typedef uint64_t t_weight;
	//#define GRAPH_INFINITY	UINT64_MAX
        #ifdef __LP64__
                #define S_GRAPH_WEIGHT_FORMAT   "%lu"
        #else
                #define S_GRAPH_WEIGHT_FORMAT   "%llu"
        #endif
	#define S_GRAPH_MULTIPLIER 1000000
#else
	typedef float t_weight;
	//#define GRAPH_INFINITY	INFINITY
	#define S_GRAPH_WEIGHT_FORMAT	"%.2f"
	#define S_GRAPH_MULTIPLIER 1.0
#endif

#define PROB_THRESHOLD 0.5

typedef struct {

	int numberOfNodes;
	int downlink;
	int aggregation;
	t_list ** neighborhood;
	int * associationVector;
	int * channelVector;
	double * airtimeSum;
	double * nodeTransProb;
	double * nodeAvgSuccessProb;
	int * nodeTransAttempts;
	t_array * staArray;
	t_array * apArray;
	int * staNumPerAP;
	int conflictThreshold;
	t_list ** interferingNodes;
	//t_set ** neighborDisabled;
	int ** neighborhoodMatrix;
	int ** interferenceMatrix;
	int * changed_neighborhood_nodes;
} t_sgraph;

typedef struct {
	double zvalue;
	double airtime;
} t_link_params;

t_sgraph * sGraphNew(t_array * staArray, t_array * apArray, int downlink, int aggregation);
void sGraphAddLink(t_sgraph * graph, int src, int dst);
void sGraphRemoveLink(t_sgraph * graph, int src, int dst);
t_list * sGraphGetNeighbors(t_sgraph * graph, int nodeIndex);
int sGraphGetStaID(t_sgraph * graph, int sta_index);
int sGraphGetCurrentAssociation(t_sgraph * graph, int sta_index);
int sGraphGetCurrentChannel(t_sgraph * graph, int sta_index);
float sGraphGetSTAExpectedThroughput(t_sgraph * graph, int sta_index, t_link_params *** linksParams);
float sGraphGetSTAExpectedThroughputBasedOnInterference(t_graph * topoGraph, t_sgraph * graph, t_array * packetSizes, int sta_index, t_link_params *** linksParams);
void sGraphMarkConflictArray(t_array * conflictArray, t_sgraph * graph, int nodeIndex);
void sGraphChangeAssociation(t_graph * topoGraph, t_sgraph * graph, int sta, int ap, int channel, t_link_params *** linksParams);
void sGraphPrintExpectedThroughput(t_sgraph * graph, t_link_params *** linksParams);
int sGraphSize(t_sgraph * graph);
t_weight sGraphGetCost(t_sgraph * graph, int src, int dst);
void sGraphFree(t_sgraph * graph);
void sGraphPrint(t_sgraph * graph);
void sGraphPrintAssociations(t_sgraph * graph);
long getSGraphUID(t_sgraph * graph, int apArraySize);
long getAssocUIDIfChanged(t_sgraph * graph, int apArraySize, int staId, int apId);
float sGraphGetSTABestCaseExpectedThroughputGivenAP(t_graph * topoGraph, t_sgraph * graph, int packetSize, int sta_index, int ap_id, int channel, t_link_params *** linksParams);
float sGraphGetSTABestCaseAccumulatedProbabilityGivenAP(t_graph * topoGraph, int packetSize, int sta_id, int ap_id, int channel, t_link_params *** linksParams, int downlink);
void sGraphAddAllFromCombination(t_array * combination, t_graph * topoGraph, t_sgraph * graph);
void updateAllAirTimesAndProbabilities(t_graph * topoGraph, t_sgraph * graph, t_link_params *** linksParams);

#endif

