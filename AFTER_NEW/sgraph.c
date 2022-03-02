#include "sgraph.h"
#include "memory.h"

t_sgraph * sGraphNew(t_array * staArray) {

	t_sgraph * graph;
	int i;

	MALLOC(graph, sizeof(t_sgraph));
	graph->numberOfNodes = arrayLength(staArray);

	graph->staArray = staArray;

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

	listAdd(graph->neighborhood[sta_src], sta_dst);

	//MALLOC(node2, sizeof(int));
	//* node2 = sta_src;
	listAdd(graph->neighborhood[sta_dst], sta_src);
}

void sGraphRemoveLink(t_sgraph * graph, int sta_src, int sta_dst) {
	//int * node1;
	//int * node2;

	listDel(graph->neighborhood[sta_src], sta_dst);
	listDel(graph->neighborhood[sta_dst], sta_src);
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
	arraySet(conflictArray, nodeIndex, 1);
	t_list * neighbors = graph->neighborhood[nodeIndex];
	for (int neighbor = (int) listBegin(neighbors); neighbor; neighbor = (int) listNext(neighbors)) {
		if (arrayGet(conflictArray, neighbor - 1) == 0){
			sGraphMarkConflictArray(conflictArray, graph, neighbor - 1);
		}
	}
}

int sGraphGetStaID(t_sgraph * graph, int sta_index){
	return arrayGet(graph->staArray, sta_index);
}

int sGraphGetCurrentAssociation(t_sgraph * graph, int sta_index){
	return graph->associationVector[sta_index];
}

int sGraphGetCurrentChannel(t_sgraph * graph, int sta_index){
	return graph->channelVector[sta_index];
}

void sGraphChangeAssociation(t_graph * topoGraph, t_sgraph * graph, int sta_index, int ap, int channel, t_link_params *** linksParams){

	int staId = arrayGet(graph->staArray, sta_index);
	int previously_associated = graph->associationVector[sta_index];
	if(previously_associated >= 0){
		float previous_airtime = linksParams[staId][previously_associated]->airtime;
		
		//int * neighbor;
		for (int neighbor = (int) listBegin(graph->neighborhood[sta_index]); neighbor; neighbor = (int) listNext(graph->neighborhood[sta_index])) {
			int neighborIndex = neighbor - 1;
			//printf("Neighbor DEL %d\n", arrayGet(graph->staArray,neighborIndex));
			graph->airtimeSum[neighborIndex] = graph->airtimeSum[neighborIndex] - previous_airtime;
			
			listDel(graph->neighborhood[neighborIndex], (int *) (sta_index + 1));
		}

		listFree(graph->neighborhood[sta_index]); // Access with STA Index + 1 since Stas are stored with Index + 1 in neighbor list
		graph->neighborhood[sta_index] = listNew();
	}
	graph->associationVector[sta_index] = ap;
	graph->channelVector[sta_index] = channel;

	checkConflictingLinks(topoGraph, graph, sta_index); //Check Conflicts

	float new_airtime = linksParams[staId][ap]->airtime;
	float airtimesSum = 0;
	for (int neighbor = (int) listBegin(graph->neighborhood[sta_index]); neighbor; neighbor = (int) listNext(graph->neighborhood[sta_index])) {
		
		//int aux = (int) neighbor;
		int neighborIndex = neighbor - 1;
		//printf("Neighbor SUM %d\n", arrayGet(graph->staArray,neighborIndex));
		graph->airtimeSum[neighborIndex] = graph->airtimeSum[neighborIndex] + new_airtime; 	//Add airtime to new neighbors.
		airtimesSum += linksParams[(int) arrayGet(graph->staArray,neighborIndex)][graph->associationVector[neighborIndex]]->airtime;
	}

	graph->airtimeSum[sta_index] = airtimesSum + linksParams[staId][ap]->airtime;
	//printf("Assoc. %d -> %d, ATS: %f\n", staId, ap, graph->airtimeSum[sta_index]);
}

int checkConflict(t_graph * graph, int headL1, int tailL1, int headL2, int tailL2){
	//#define CONFLICT_LIMIAR		(GRAPH_MULTIPLIER / 0.01)
	/*
	if ((graphGetCost(graph, headL1, headL2) < CONFLICT_LIMIAR) || 
	   (graphGetCost(graph, headL2, headL1) < CONFLICT_LIMIAR) || 
	   (graphGetCost(graph, headL2, tailL1) < CONFLICT_LIMIAR) || 
	   (graphGetCost(graph, headL1, tailL2) < CONFLICT_LIMIAR)) {
		   return 1;
	}
	*/
	if ((graphCheckLinkConflict(graph, headL1, headL2)) || 
	   (graphCheckLinkConflict(graph, headL2, headL1)) || 
	   (graphCheckLinkConflict(graph, headL2, tailL1)) || 
	   (graphCheckLinkConflict(graph, headL1, tailL2))) {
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
				int staOfInterestId = (int) arrayGet(graph->staArray,staOfInterest);
				int sta2Id = (int) arrayGet(graph->staArray,sta2);
				if(checkConflict(topoGraph, staOfInterestId, ap1, sta2Id, ap2)){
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
					listAdd(graph->neighborhood[staOfInterest], (int *) (sta2 + 1)); //Adds STA Index + 1 to avoid conflicting with zero pointer.
					//printf("%d LIST ADD: %d\n", arrayGet(graph->staArray,sta2), arrayGet(graph->staArray,staOfInterest));
					listAdd(graph->neighborhood[sta2], (int *) (staOfInterest + 1));
				}
			}
		}
	}
}

int sGraphGetAirtimeSum(t_sgraph * graph, int sta_index){
	return arrayGet(graph->airtimeSum, sta_index);
}

float sGraphGetSTAExpectedThroughput(t_sgraph * graph, int sta_index, t_link_params *** linksParams){
	if (graph->airtimeSum[sta_index] >= 0) {
		int staId = arrayGet(graph->staArray,sta_index);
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

void sGraphSetAirtimeSum(t_sgraph * graph, int sta, int value){

	arraySet(graph->airtimeSum, sta, value);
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

	int i, j;
	int * neighbor;

	printf("Neighborhood:\n\n");
	for (i = 0; i < graph->numberOfNodes; i++) {
		printf("%d : ", i);
		for (neighbor = listBegin(graphGetNeighbors(graph, i)); neighbor; neighbor = listNext(graphGetNeighbors(graph, i))) {

			printf(" %d,", * neighbor);
		}
		printf("\n");
	}
}


