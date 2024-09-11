#include "graph.h"
#include "memory.h"

t_graph * graphNew(int numberOfNodes) {

	t_graph * graph;
	int i, j;

	MALLOC(graph, sizeof(t_graph));
	graph->numberOfNodes = numberOfNodes;

	MALLOC(graph->neighborhood, numberOfNodes * sizeof(t_list *));
	for (i = 0; i < numberOfNodes; i++) graph->neighborhood[i] = listNew();

	MALLOC(graph->neighborDisabled, numberOfNodes * sizeof(t_set *));
	for (i = 0; i < numberOfNodes; i++) graph->neighborDisabled[i] = setNew();

	MALLOC(graph->adj, numberOfNodes * sizeof(t_weight *));
	for (i = 0; i < numberOfNodes; i++) {
		
		MALLOC(graph->adj[i], numberOfNodes * sizeof(t_weight));
		for (j = 0; j < numberOfNodes; j++) {
		
			if (i == j) graph->adj[i][j] = 0;
			else graph->adj[i][j] = GRAPH_WORST_WEIGHT;
		}
	}

	return(graph);
}

void graphAddLink(t_graph * graph, int src, int dst, float cost) {

	int * node;

	if (graph->adj[src][dst] == GRAPH_WORST_WEIGHT) {

		MALLOC(node, sizeof(int));
		* node = dst;
#ifndef USE_SIGNAL_METRIC
		if(cost > COST_LIMIT) cost = COST_LIMIT;
#endif
		graph->adj[src][dst] = (t_weight) GRAPH_MULTIPLIER * cost;
		listAdd(graph->neighborhood[src], node);
	}
	else if (src == dst && graph->adj[src][dst] == 0) {

		MALLOC(node, sizeof(int));
		* node = dst;
#ifndef USE_SIGNAL_METRIC
		if(cost > COST_LIMIT) cost = COST_LIMIT;
#endif
		graph->adj[src][dst] = (t_weight) GRAPH_MULTIPLIER * cost;
		listAdd(graph->neighborhood[src], node);
	}
}

t_list * graphGetNeighbors(t_graph * graph, int node) {

	return(graph->neighborhood[node]);
}

int graphSize(t_graph * graph) {

	return(graph->numberOfNodes);
}

t_weight graphGetCost(t_graph * graph, int src, int dst) {

	if(graphIsDisabled(graph,src,dst)) return GRAPH_WORST_WEIGHT;

	return(graph->adj[src][dst]);
}

void graphFree(t_graph * graph) {
	
	int i;

	for (i = 0; i < graph->numberOfNodes; i++) {

		listFreeWithData(graph->neighborhood[i]);
		free(graph->neighborhood[i]);
		setFree(graph->neighborDisabled[i]);
		free(graph->neighborDisabled[i]);
		free(graph->adj[i]);
		
	}

	free(graph->neighborhood);
	free(graph->neighborDisabled);
	free(graph->adj);
}

void graphDisableLink(t_graph * graph, int src, int dst) {

	int * neighbor;
	for (neighbor = listBegin(graph->neighborhood[src]); neighbor; neighbor = listNext(graph->neighborhood[src])) {
		
		if (dst == (int) * neighbor){
			//printf("Removing neighbor %d from node %d\n", (int) * neighbor, src);
			listDel(graph->neighborhood[src], neighbor); //Remove disabled link from neighborhood
			setAdd(graph->neighborDisabled[src], dst);
		}
	}
	
}

void graphDisableNode(t_graph * graph, int node) {

	int i;

	for (i = 0; i < graph->numberOfNodes; i++) {

		if (i == node) continue ;
#ifdef USE_SIGNAL_METRIC
		if (graph->adj[i][node] > GRAPH_WORST_WEIGHT) 
			setAdd(graph->neighborDisabled[i], node);
#else
		if (graph->adj[i][node] < GRAPH_WORST_WEIGHT) 
			setAdd(graph->neighborDisabled[i], node);
#endif
	}
}

void graphReenableAll(t_graph * graph) {

	int i;
	for (i = 0; i < graph->numberOfNodes; i++) {
		if(setSize(graph->neighborDisabled[i]) > 0){
			t_list * disabledElements = setGetElements(graph->neighborDisabled[i]);
			for (int disabledNeighbor = (long) listBegin(disabledElements); disabledNeighbor; disabledNeighbor = (long) listNext(disabledElements)) {
				//printf("Adding neighbor %d on node %d\n", disabledNeighbor - 1, i);
				int * node;
				MALLOC(node, sizeof(int));
				* node = disabledNeighbor - 1;
				listAdd(graph->neighborhood[i], node);
			}
			listFree(disabledElements);
			free(disabledElements);
			setClear(graph->neighborDisabled[i]);
		}
	}
}

int graphIsDisabled(t_graph * graph, int src, int dst) {

	return(setIsElementOf(graph->neighborDisabled[src], dst));
}

void graphPrint(t_graph * graph) {

	int i, j;
	int * neighbor;

	printf("Adjacence matrix:\n\n");
	for (i = 0; i < graph->numberOfNodes; i++) {
		for (j = 0; j < graph->numberOfNodes; j++) {

			
#ifdef USE_SIGNAL_METRIC
			printf(WEIGHT_FORMAT " ", graphGetCost(graph,i,j) / GRAPH_MULTIPLIER);
#else
			if (graphGetCost(graph,i,j) == GRAPH_WORST_WEIGHT)
				printf("inf ");
			else
				printf(WEIGHT_FORMAT " ", graphGetCost(graph,i,j));
#endif


		}
		printf("\n");
	}
	printf("\n");

	printf("Neighborhood:\n\n");
	for (i = 0; i < graph->numberOfNodes; i++) {
		printf("%d : ", i);
		for (neighbor = listBegin(graphGetNeighbors(graph, i)); neighbor; neighbor = listNext(graphGetNeighbors(graph, i))) {

			printf(" %d,", * neighbor);
		}
		printf("\n");
	}
}

int graphCheckLinkConflict(t_graph * graph, int src, int dst){
#ifdef USE_SIGNAL_METRIC
	//#define CONFLICT_LIMIAR		(-76.956 * GRAPH_MULTIPLIER)  //Based on SNR (dB) of 17.01, which gives a Signal of -76.956 using a Noise of -93.966
	#define CONFLICT_LIMIAR		(-82 * GRAPH_MULTIPLIER)  //Based on ThresholdPreambleDetectionModel that considers signal values above -82 dBm or an SNR >= 4 dB
	double limiar = CONFLICT_LIMIAR;
	int cost = graphGetCost(graph, src, dst);
	return cost >= limiar;
#else
	#define CONFLICT_LIMIAR		(GRAPH_MULTIPLIER / 0.01)
	//#define CONFLICT_LIMIAR		GRAPH_INFINITY
	return graphGetCost(graph, src, dst) < CONFLICT_LIMIAR;
#endif
}


