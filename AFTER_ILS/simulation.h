#ifndef __SIMULATION_H__
#define __SIMULATION_H__

#include "graph.h"
#include "array.h"

typedef struct {
		float * meanIntervalFlow;
		float * packetsLossFlows;
		float * delayFlows;
		float meanInterval;
} t_return;


t_return * simulationSimulate(t_graph * graph, t_array * paths, t_array * FlowTimes);


#endif

