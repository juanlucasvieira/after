#include "sgraph.h"
#include "memory.h"

t_sgraph * sGraphNew(t_array * staArray) {

	t_sgraph * graph;
	int i;

	MALLOC(graph, sizeof(t_sgraph));
	graph->numberOfNodes = arrayLength(staArray);

	graph->staArray = staArray;

	graph->conflictThreshold = -82; //DEFAULT CONFLICT THRESHOLD

	MALLOC(graph->neighborhood, graph->numberOfNodes * sizeof(t_list *));
	for (i = 0; i < graph->numberOfNodes; i++) graph->neighborhood[i] = listNew();

	MALLOC(graph->associationVector, graph->numberOfNodes * sizeof(int));
	for (i = 0; i < graph->numberOfNodes; i++) graph->associationVector[i] = -1;

	MALLOC(graph->channelVector, graph->numberOfNodes * sizeof(int));
	for (i = 0; i < graph->numberOfNodes; i++) graph->channelVector[i] = -1;

	MALLOC(graph->airtimeSum, graph->numberOfNodes * sizeof(float));
	for (i = 0; i < graph->numberOfNodes; i++) graph->airtimeSum[i] = -1;

	//MALLOC(graph->neighborDisabled, numberOfNodes * sizeof(t_set *));
	//for (i = 0; i < numberOfNodes; i++) graph->neighborDisabled[i] = setNew();

	//MALLOC(graph->adj, numberOfNodes * sizeof(t_weight *));
	//for (i = 0; i < numberOfNodes; i++) {
	//	
	//	MALLOC(graph->adj[i], numberOfNodes * sizeof(t_weight));
	//	for (j = 0; j < numberOfNodes; j++) {
	//	
	//		if (i == j) graph->adj[i][j] = 0;
	//		else graph->adj[i][j] = GRAPH_INFINITY;
	//	}
	//}

	return(graph);
}

void sGraphAddLink(t_sgraph * graph, int sta_src, int sta_dst) {

	listAdd(graph->neighborhood[sta_src], (void *) (long) (sta_dst + 1));

	listAdd(graph->neighborhood[sta_dst], (void *) (long) (sta_src + 1));
}

void sGraphRemoveLink(t_sgraph * graph, int sta_src, int sta_dst) {
	//int * node1;
	//int * node2;

	listDel(graph->neighborhood[sta_src], (void *) (long) (sta_dst + 1));
	listDel(graph->neighborhood[sta_dst], (void *) (long) (sta_src + 1));
}

t_list * sGraphGetNeighbors(t_sgraph * graph, int nodeIndex) {

	return(graph->neighborhood[nodeIndex]);
}

//void sGraphMarkConflictArray(t_array * conflictArray, t_sgraph * graph, int nodeIndex) {
//	t_list * neighbors = graph->neighborhood[nodeIndex];
//	for (int neighbor = (int) listBegin(neighbors); neighbor; neighbor = (int) listNext(neighbors)) {
//		arraySet(conflictArray, neighbor - 1, 1);
//	}
//}

void sGraphMarkConflictArray(t_array * conflictArray, t_sgraph * graph, int nodeIndex) {
	arraySet(conflictArray, nodeIndex, (void *) (long) 1);
	t_list * neighbors = graph->neighborhood[nodeIndex];
	for (int neighbor = (long) listBegin(neighbors); neighbor; neighbor = (long) listNext(neighbors)) {
		if (arrayGet(conflictArray, neighbor - 1) == 0){
			sGraphMarkConflictArray(conflictArray, graph, neighbor - 1);
		}
	}
}

int sGraphGetStaID(t_sgraph * graph, int sta_index){
	return (int) (long) arrayGet(graph->staArray, sta_index);
}

int sGraphGetCurrentAssociation(t_sgraph * graph, int sta_index){
	return graph->associationVector[sta_index];
}

int sGraphGetCurrentChannel(t_sgraph * graph, int sta_index){
	return graph->channelVector[sta_index];
}

int sGraphCheckLinkConflict(t_graph * graph, int src, int dst, int conflictThreshold){
#ifdef USE_SIGNAL_METRIC
	//#define CONFLICT_LIMIAR		(-82 * GRAPH_MULTIPLIER)  //Based on ThresholdPreambleDetectionModel that considers signal values above -82 dBm or an SNR >= 4 dB
	double limiar = conflictThreshold * GRAPH_MULTIPLIER;
	int cost = graphGetCost(graph, src, dst);
	return cost >= limiar;
#else
	#define CONFLICT_LIMIAR		(GRAPH_MULTIPLIER / 0.01)
	return graphGetCost(graph, src, dst) < CONFLICT_LIMIAR;
#endif
}

int checkConflict(t_graph * graph, int headL1, int tailL1, int headL2, int tailL2, int conflictThreshold){
	//#define CONFLICT_LIMIAR		(GRAPH_MULTIPLIER / 0.01)
	/*
	if ((graphGetCost(graph, headL1, headL2) < CONFLICT_LIMIAR) || 
	   (graphGetCost(graph, headL2, headL1) < CONFLICT_LIMIAR) || 
	   (graphGetCost(graph, headL2, tailL1) < CONFLICT_LIMIAR) || 
	   (graphGetCost(graph, headL1, tailL2) < CONFLICT_LIMIAR)) {
		   return 1;
	}
	*/
	if ((sGraphCheckLinkConflict(graph, headL1, headL2, conflictThreshold)) || 
	   (sGraphCheckLinkConflict(graph, headL2, headL1, conflictThreshold)) || 
	   (sGraphCheckLinkConflict(graph, headL2, tailL1, conflictThreshold)) || 
	   (sGraphCheckLinkConflict(graph, headL1, tailL2, conflictThreshold))) {
		   return 1;
	}
	return 0;
}

void checkConflictingLinks(t_graph * topoGraph, t_sgraph * graph, int staOfInterest) {

	int channel = graph->channelVector[staOfInterest];

	for (int sta2 = 0; sta2 < graph->numberOfNodes; sta2++) {
		if(sta2 != staOfInterest && channel == graph->channelVector[sta2] && graph->channelVector[sta2] >= 0){ //If channels are different, no need to check
			int ap1 = graph->associationVector[staOfInterest];
			int ap2 = graph->associationVector[sta2];
			if(ap2 >= 0){
				int staOfInterestId = (long) arrayGet(graph->staArray,staOfInterest);
				int sta2Id = (long) arrayGet(graph->staArray,sta2);
				if(checkConflict(topoGraph, staOfInterestId, ap1, sta2Id, ap2, graph->conflictThreshold)){
					//printf("STA %d conflicts with STA %d\n", staOfInterestId, sta2Id);
					//int * sta2P;
					//int * staOfIntP;
					//MALLOC(sta2P, sizeof(int));
					//MALLOC(staOfIntP, sizeof(int));
					//* sta2P = sta2;
					//* staOfIntP = staOfInterest;
					//listAdd(graph->neighborhood[staOfInterest], sta2P); //(int *) sta2  //TODO: ADD STA + 1 in LIST, RECOVER STA - 1
					//listAdd(graph->neighborhood[sta2], staOfIntP);
					//printf("%d LIST ADD: %d\n", arrayGet(graph->staArray,staOfInterest), arrayGet(graph->staArray,sta2));
					listAdd(graph->neighborhood[staOfInterest], (void *) (long) (sta2 + 1)); //Adds STA Index + 1 to avoid conflicting with zero pointer.
					//printf("%d LIST ADD: %d\n", arrayGet(graph->staArray,sta2), arrayGet(graph->staArray,staOfInterest));
					listAdd(graph->neighborhood[sta2], (void *) (long) (staOfInterest + 1));
				}
			}
		}
	}
}

void sGraphChangeAssociation(t_graph * topoGraph, t_sgraph * graph, int sta_index, int ap, int channel, t_link_params *** linksParams){

	int staId = (long) arrayGet(graph->staArray, sta_index);
	int previously_associated = graph->associationVector[sta_index];
	if(previously_associated >= 0){
		float previous_airtime = linksParams[staId][previously_associated]->airtime;
		
		//int * neighbor;
		for (int neighbor = (long) listBegin(graph->neighborhood[sta_index]); neighbor; neighbor = (long) listNext(graph->neighborhood[sta_index])) {
			int neighborIndex = neighbor - 1;
			//printf("Neighbor DEL %d\n", arrayGet(graph->staArray,neighborIndex));
			graph->airtimeSum[neighborIndex] = graph->airtimeSum[neighborIndex] - previous_airtime;
			
			listDel(graph->neighborhood[neighborIndex], (void *) (long) (sta_index + 1));
		}

		listFree(graph->neighborhood[sta_index]); // Access with STA Index + 1 since Stas are stored with Index + 1 in neighbor list
		graph->neighborhood[sta_index] = listNew();
	}
	graph->associationVector[sta_index] = ap;
	graph->channelVector[sta_index] = channel;

	checkConflictingLinks(topoGraph, graph, sta_index); //Check Conflicts

	float new_airtime = linksParams[staId][ap]->airtime;
	float airtimesSum = 0;
	for (int neighbor = (long) listBegin(graph->neighborhood[sta_index]); neighbor; neighbor = (long) listNext(graph->neighborhood[sta_index])) {
		
		//int aux = (int) neighbor;
		int neighborIndex = neighbor - 1;
		//printf("Neighbor SUM %d\n", arrayGet(graph->staArray,neighborIndex));
		graph->airtimeSum[neighborIndex] = graph->airtimeSum[neighborIndex] + new_airtime; 	//Add airtime to new neighbors.
		airtimesSum += linksParams[(long) arrayGet(graph->staArray,neighborIndex)][graph->associationVector[neighborIndex]]->airtime;
	}

	graph->airtimeSum[sta_index] = airtimesSum + linksParams[staId][ap]->airtime;
	//printf("Assoc. %d -> %d, ATS: %f\n", staId, ap, graph->airtimeSum[sta_index]);
}

float sGraphGetSTAExpectedThroughput(t_sgraph * graph, int sta_index, t_link_params *** linksParams){
	if (graph->airtimeSum[sta_index] >= 0) {
		int staId = (long) arrayGet(graph->staArray,sta_index);
		float airtimeSum = graph->airtimeSum[sta_index] * S_GRAPH_MULTIPLIER;
		int ap = graph->associationVector[sta_index];
		float z = linksParams[staId][ap]->zvalue;
		float expThroughput = z / (float) airtimeSum;
		//printf("%d -> %d - ExpT: %f\n", staId, ap, expThroughput);
		return expThroughput;
	}
	return 0;
}

void sGraphPrintExpectedThroughput(t_sgraph * graph, t_link_params *** linksParams){
	for(int i=0; i < graph->numberOfNodes; i++){
		sGraphGetSTAExpectedThroughput(graph, i, linksParams);
	}
}

int sGraphSize(t_sgraph * graph) {

	return(graph->numberOfNodes);
}

void sGraphFree(t_sgraph * graph) {
	
	for (int i = 0; i < graph->numberOfNodes; i++) {
		listFree(graph->neighborhood[i]);
		free(graph->neighborhood[i]);
	}

	free(graph->airtimeSum);
	free(graph->associationVector);
	free(graph->channelVector);
	free(graph->neighborhood);
}

void sGraphPrint(t_sgraph * graph) {

	printf("Neighborhood:\n\n");
	for (int i = 0; i < graph->numberOfNodes; i++) {
		printf("%d : ", i);
		for (int neighbor = (long) listBegin(graph->neighborhood[i]); neighbor; neighbor = (long) listNext(graph->neighborhood[i])) {
			int neighborId = neighbor - 1;
			printf(" %d,", neighborId);
		}
		printf("\n");
	}
}




