#ifndef __SIMULATIONH_H__
#define __SIMULATIONH_H__

#include "graph.h"
#include "array.h"

#ifdef USE_SIGNAL_METRIC
    #define TIME_INFINITY INT64_MAX //Considerar trocar para INT32 as estruturas de tempo
#else
    #define TIME_INFINITY UINT64_MAX
#endif
typedef struct {
        float * packetDeliveredBetweenStates;
        float * packetSentBetweenStates;
		float * timeBetweenStates;
} t_optimal_cycle;

typedef struct {
		float * meanIntervalPerFlow;
		float * packetsLossPerFlow;
        //float * packetDeliveredPerFlow;
        //float * packetSentPerFlow;
		float * delayFlows;
		//float meanInterval;
        t_optimal_cycle * optimal;
        int isOptimal;
} t_return;

t_return * simulationSimulate(t_graph * graph, t_array * paths, t_array * flowTimes, t_array * txDurations);
t_return * simulationSimulateLight(t_graph * graph, t_array * paths, t_array * flowTimes, t_array * txDurations);

t_graph * simulationConflictGraph(t_graph * graph, t_array * paths, int * linkIndexBase);

int simulationConflictNodeIndex(int * linkIndexBase, int pathIndex, int linkIndex);

double getLinkSuccessProbability(t_graph * graph, int packetsize, int src, int dst);

#endif

