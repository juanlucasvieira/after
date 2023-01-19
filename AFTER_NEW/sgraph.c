#include "sgraph.h"
#include "memory.h"
#include "simulationh2.h"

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

	MALLOC(graph->airtimeSum, graph->numberOfNodes * sizeof(double));
	for (i = 0; i < graph->numberOfNodes; i++) graph->airtimeSum[i] = -1;

	MALLOC(graph->interferingNodes, graph->numberOfNodes * sizeof(t_list *));
	for (i = 0; i < graph->numberOfNodes; i++) graph->interferingNodes[i] = listNew();

	MALLOC(graph->nodeTransProb, graph->numberOfNodes * sizeof(double));
	for (i = 0; i < graph->numberOfNodes; i++) graph->nodeTransProb[i] = -1;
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
				} else {
					listAdd(graph->interferingNodes[staOfInterest], (void *) (long) (sta2 + 1));
					listAdd(graph->interferingNodes[sta2], (void *) (long) (staOfInterest + 1));
				}
			}
		}
	}
}

double calculateNodeTransmissionProbability(t_sgraph * graph, int node_index, t_link_params *** linksParams){
	int nid = (long) arrayGet(graph->staArray, node_index);
	int ap = graph->associationVector[node_index];
	double airtime = linksParams[nid][ap]->airtime * S_GRAPH_MULTIPLIER;
	double airtimeSum = graph->airtimeSum[node_index] * S_GRAPH_MULTIPLIER;
	//printf("Node %d transmission Probability: %f (%f/%f)\n", nid, (airtime / airtimeSum), airtime, airtimeSum);
	return (airtime / airtimeSum);
}

double getNodeTransmissionProbability(t_sgraph * graph, int node_index, t_link_params *** linksParams){
	if (graph->nodeTransProb[node_index] < 0){
		graph->nodeTransProb[node_index] = calculateNodeTransmissionProbability(graph, node_index, linksParams);
	}
	return graph->nodeTransProb[node_index];
}

float calculateSuccessProbability(t_graph * topoGraph, t_sgraph * graph, int node_index, t_array * state){
	int nid = (long) arrayGet(graph->staArray, node_index);
	int ap = graph->associationVector[node_index];
	double noisePlusInterference = dbmToW(NOISE);
	for (int interfering = (long) listBegin(graph->interferingNodes[node_index]); interfering; interfering = (long) listNext(graph->interferingNodes[node_index])) {
		int interferingNodeIndex = interfering - 1;
		int interferingNodeId = (long) arrayGet(graph->staArray, interferingNodeIndex);
		if ((long) arrayGet(state, interferingNodeId) > 0){
			noisePlusInterference += getLinkSignalInWatts(topoGraph, interferingNodeId, ap);
		}
	}
	double noisePlusInterferenceIndBm = wToDBm(noisePlusInterference);
	double chunkSuccessRate = getLinkSuccessProbabilityWithInterference(topoGraph, noisePlusInterferenceIndBm, CHUNKSIZE, nid, ap);
	return (float) chunkSuccessRate;
}

int markClusters(t_sgraph * graph, int node_index, t_array * marked_clusters){
	arrayClear(marked_clusters);
	int cluster_id = 1;
	arraySet(marked_clusters, (long) arrayGet(graph->staArray, node_index), (void *) (long) cluster_id);
	for (int interfering = (long) listBegin(graph->interferingNodes[node_index]); interfering; interfering = (long) listNext(graph->interferingNodes[node_index])) {
		int nindex = interfering - 1;
		if ((long) arrayGet(marked_clusters, (long) arrayGet(graph->staArray, nindex)) == 0){
			cluster_id += 1;
		}
		arraySet(marked_clusters, (long) arrayGet(graph->staArray, nindex), (void *) (long) cluster_id);
		for (int neighbor = (long) listBegin(graph->neighborhood[nindex]); neighbor; neighbor = (long) listNext(graph->neighborhood[nindex])) {
			int neighborIndex = neighbor - 1;
			arraySet(marked_clusters, (long) arrayGet(graph->staArray, neighborIndex), (void *) (long) cluster_id);
		}
	}
	return cluster_id;
}

float calculateTransmissionProbability(t_sgraph * graph, int node_index, t_array * state, t_array * marked_clusters, t_array * enabledAtEachCluster, t_link_params *** linksParams){
	float total = 1;
	float p = getNodeTransmissionProbability(graph, node_index, linksParams);
	//printf(">> PT -> total[%f] * P(%ld) [%f] = %f\n", total, (long) arrayGet(graph->staArray, node_index), p, total * p);		
	total *= p;
	if (total == 0) {
		//printf("Node %ld cannot transmit!", (long) arrayGet(graph->staArray, node_index));
		return total;
	}
	for (int interfering = (long) listBegin(graph->interferingNodes[node_index]); interfering; interfering = (long) listNext(graph->interferingNodes[node_index])) {
		int nindex = interfering - 1;
		int nid = (long) arrayGet(graph->staArray, nindex);
		if ((long) arrayGet(state, nid) == 0) continue; //Cluster probability already calculated
		float clusterProbSum = 0;
		int cluster_id = (long) arrayGet(marked_clusters, nid);
		if ((long) arrayGet(state, nid) > 0){
			p = getNodeTransmissionProbability(graph, nindex, linksParams);
			//printf(">> PT -> total[%f] * P(%ld) [%f] = %f\n", total, (long) arrayGet(graph->staArray, nindex), p, total * p);
			total *= p;
		} else {
			if ((long) arrayGet(enabledAtEachCluster, cluster_id - 1) == 0){
				for (int neighbor = (long) listBegin(graph->neighborhood[nindex]); neighbor; neighbor = (long) listNext(graph->neighborhood[nindex])) {
					int neighborIndex = neighbor - 1;
					int neighborId = (long) arrayGet(graph->staArray, neighborIndex);
					if ((long) arrayGet(state, neighborId) == 0) continue; // Neighbor is not interfering with node
					p = getNodeTransmissionProbability(graph, neighborIndex, linksParams);
					//printf(">> PT -> P(Cluster) [%f] + P(%ld) [%f] = %f\n", clusterProbSum, (long) arrayGet(graph->staArray, neighborIndex), p, clusterProbSum + p);
					clusterProbSum += p;
					arraySet(state, neighborId, (void *) (long) 0);
				}
				p = getNodeTransmissionProbability(graph, nindex, linksParams);
				//printf(">> PT -> P(Cluster) [%f] + P(%d) [%f] = %f\n", clusterProbSum, nid, p, clusterProbSum + p);
				clusterProbSum += p;	
				if(clusterProbSum > 1){
					clusterProbSum = 1;
				}
				//printf(">> PT -> total[%f] * (1-P(Cluster)) [%f] = %f\n", total, (1-clusterProbSum), total * (1-clusterProbSum));
				total *= (1-clusterProbSum);
				arraySet(state, nid, (void *) (long) 0);
			} 
		}
	}
	return total;
}

float calculateProbability(t_graph * topoGraph, t_sgraph * graph, int sta_index, t_link_params *** linksParams){
	float weightedProbability = 0;
	float weightsSum = 0;
	int staId = (long) arrayGet(graph->staArray, sta_index);
	int interferingNodesNumber = listLength(graph->interferingNodes[sta_index]);
	//printf("Calculate Probability of node %d\n", staId);
	//printf("Node %d has %d interfering nodes\n", staId, interferingNodesNumber);
	t_array * transmissionControl = arrayNew(interferingNodesNumber + 1);
	arraySet(transmissionControl, 0, (void *) (long) staId + 1);
	int idx = 1;
	//printf("Interfering:[");
	for (int interfering = (long) listBegin(graph->interferingNodes[sta_index]); interfering; interfering = (long) listNext(graph->interferingNodes[sta_index])) {
		int interferingNodeIndex = interfering - 1;
		int interferingNodeId = (long) arrayGet(graph->staArray, interferingNodeIndex);
		//printf("%d, ", interferingNodeId);
		arraySet(transmissionControl, idx, (void *) (long) ((interferingNodeId + 1) * -1));
		idx += 1;
	}
	//printf("]\n");
	//int i = interferingNodesNumber - 1;
	t_array * state = arrayNew(graph->numberOfNodes);
	arrayClear(state);

	t_array * marked_clusters = arrayNew(graph->numberOfNodes);

	int number_of_clusters = markClusters(graph, sta_index, marked_clusters);
	//printf("Number of clusters: %d\n", number_of_clusters);
	t_array * enabledAtEachCluster = arrayNew(number_of_clusters);
	arrayClear(enabledAtEachCluster);

	//printf("Marked: [");
	//for (int i = 0 ; i < arrayLength(marked_clusters);i++){
	//	printf("%ld, ", (long) arrayGet(marked_clusters, i));
	//}
	//printf("]\n");

	//sGraphPrint(graph);
	//checkNeighborsDebug(graph);
	int remainingPossibilities = 1;
	while(remainingPossibilities){
		remainingPossibilities = 0;
		//printf("%d\n",j);
		// Set 1 in the nodes that are transmitting
		//printf("Combination: ");
		for (int k = 0 ; k < arrayLength(transmissionControl);k++){
			int id = (long) arrayGet(transmissionControl, k);
			if ((long) arrayGet(transmissionControl, k) > 0){
				//printf("%d, ",abs(id)-1);
				arraySet(state, abs(id)-1, (void *) (long) 1);
				//printf("Setting position %d to 1\n", abs(id)-1);
			} else {
				//printf("%d, ",(abs(id)-1)*-1);
				arraySet(state, abs(id)-1, (void *) (long) -1);
			}
		}
		//printf("\n");

		//Calculates probabilities
		float t_p = calculateTransmissionProbability(graph, sta_index, state, marked_clusters, enabledAtEachCluster, linksParams); //Can be stored to reduce overhead?
		//printf("Transmission Probability: %f\n", t_p);
		if (t_p > 0){
			//Calculate success probability
			float t_s = calculateSuccessProbability(topoGraph, graph, sta_index, state);
			//printf("> Pweighted [%f] + PT(Interfering) [%f] * PS(%d) [%f] = %f\n", weightedProbability, t_p, staId, t_s, t_p * t_s);
			weightedProbability += t_p * t_s;
			weightsSum += t_p;
		}

		int nextCombination = 1;
		// Update array that controls transmission possibilities
		while (nextCombination){
			int j = 0;
			for(j = interferingNodesNumber; j > 0; j--){
				//printf("%ld, ", (long) arrayGet(transmissionControl, j));
				int n = (long) arrayGet(transmissionControl, j);
				int cluster_id = (long) arrayGet(marked_clusters, abs(n)-1);
				if (n < 0){
					arraySet(transmissionControl, j, (void *) (long) (((long) arrayGet(transmissionControl, j)) * -1)); //Enable
					arrayInc(enabledAtEachCluster, cluster_id - 1);
					//printf("Increasing one from cluster %d\n", cluster_id);
					if ((long) arrayGet(enabledAtEachCluster, cluster_id - 1) <= 1){ //Valid combination
						remainingPossibilities = 1;
						nextCombination = 0;
						break;
					} else {
						break;
					}
				} else {
					arraySet(transmissionControl, j, (void *) (long) (((long) arrayGet(transmissionControl, j)) * -1)); // Disable
					arrayDec(enabledAtEachCluster, cluster_id - 1);
					//printf("Decreasing one from cluster %d\n", cluster_id);
				}
			}
			if (j == 0){
				nextCombination = 0;
				remainingPossibilities = 0;
			}
		}

		//printf("Enabled at each cluster: [");
		//for (int i = 0 ; i < number_of_clusters ;i++){
		//	printf("%ld, ", (long) arrayGet(enabledAtEachCluster, i));
		//}
		//printf("]\n");
		
		//printf("BLA\n");
		arrayClear(state);
	}
	//exit(0);

	if (weightedProbability == 0 && weightsSum == 0){
		//printf("Error? %d Numerator: %f / Denominator: %f\n",staId, weightedProbability, weightsSum);
		//exit(0);
	}
	if (weightedProbability == 0 || weightsSum == 0){
		//printf("%d Numerator: %f / Denominator: %f\n",staId, weightedProbability, weightsSum);
		return 0;
	} else {
		return (weightedProbability/weightsSum);
	}
}

void sGraphChangeAssociation(t_graph * topoGraph, t_sgraph * graph, int sta_index, int ap, int channel, t_link_params *** linksParams){
	//t_list * modifiedIndexes = listNew();
	int staId = (long) arrayGet(graph->staArray, sta_index);
	int previously_associated = graph->associationVector[sta_index];
	if(previously_associated >= 0){
		double previous_airtime = linksParams[staId][previously_associated]->airtime;
		
		//int * neighbor;
		for (int neighbor = (long) listBegin(graph->neighborhood[sta_index]); neighbor; neighbor = (long) listNext(graph->neighborhood[sta_index])) {
			int neighborIndex = neighbor - 1;
			//printf("Neighbor DEL %d\n", arrayGet(graph->staArray,neighborIndex));
			graph->airtimeSum[neighborIndex] = graph->airtimeSum[neighborIndex] - previous_airtime;
			
			listDel(graph->neighborhood[neighborIndex], (void *) (long) (sta_index + 1));

			graph->nodeTransProb[neighborIndex] = calculateNodeTransmissionProbability(graph, neighborIndex, linksParams);

			//listAdd(modifiedIndexes, (void *) (long) (neighborIndex + 1));
			//graph->nodeAvgSuccessProb[neighborIndex] = calculateProbability(topoGraph, graph, neighborIndex, linksParams);
		}

		for (int neighbor = (long) listBegin(graph->interferingNodes[sta_index]); neighbor; neighbor = (long) listNext(graph->interferingNodes[sta_index])) {
			int neighborIndex = neighbor - 1;
			listDel(graph->interferingNodes[neighborIndex], (void *) (long) (sta_index + 1));
		}

		listFree(graph->neighborhood[sta_index]); // Access with STA Index + 1 since Stas are stored with Index + 1 in neighbor list
		graph->neighborhood[sta_index] = listNew();
		listFree(graph->interferingNodes[sta_index]);
		graph->interferingNodes[sta_index] = listNew();
	}
	graph->associationVector[sta_index] = ap;
	graph->channelVector[sta_index] = channel;

	checkConflictingLinks(topoGraph, graph, sta_index); //Check Conflicts

	double new_airtime = linksParams[staId][ap]->airtime;
	double airtimesSum = 0;

	for (int neighbor = (long) listBegin(graph->neighborhood[sta_index]); neighbor; neighbor = (long) listNext(graph->neighborhood[sta_index])) {
		
		//int aux = (int) neighbor;
		int neighborIndex = neighbor - 1;
		//printf("Neighbor SUM %d\n", arrayGet(graph->staArray,neighborIndex));
		graph->airtimeSum[neighborIndex] = graph->airtimeSum[neighborIndex] + new_airtime; 	//Add airtime to new neighbors.
		//printf("Neighbor airtime sum %f\n", graph->airtimeSum[neighborIndex]);
		
		airtimesSum += linksParams[(long) arrayGet(graph->staArray,neighborIndex)][graph->associationVector[neighborIndex]]->airtime;

		graph->nodeTransProb[neighborIndex] = calculateNodeTransmissionProbability(graph, neighborIndex, linksParams);
		//listAdd(modifiedIndexes, (void *) (long) (neighborIndex + 1));
		//graph->nodeAvgSuccessProb[neighborIndex] = calculateProbability(topoGraph, graph, neighborIndex, linksParams);
	}

	graph->airtimeSum[sta_index] = airtimesSum + linksParams[staId][ap]->airtime;

	graph->nodeTransProb[sta_index] = calculateNodeTransmissionProbability(graph, sta_index, linksParams);
	//listAdd(modifiedIndexes, (void *) (long) (sta_index + 1));
	//graph->nodeAvgSuccessProb[sta_index] = calculateProbability(topoGraph, graph, sta_index, linksParams);
	//printf("Assoc. %d -> %d, ATS: %f\n", staId, ap, graph->airtimeSum[sta_index]);
	//for (int midx = (long) listBegin(modifiedIndexes); midx; midx = (long) listNext(modifiedIndexes)) {
	//	int modifiedIndexes = midx - 1;
	//	graph->nodeAvgSuccessProb[modifiedIndexes] = calculateProbability(topoGraph, graph, modifiedIndexes, linksParams);
	//}
}





float sGraphGetSTAExpectedThroughputBasedOnInterference(t_graph * topoGraph, t_sgraph * graph, int packetSize, int sta_index, t_link_params *** linksParams){
	if (graph->airtimeSum[sta_index] >= 0) {
		float p = calculateProbability(topoGraph, graph, sta_index, linksParams);
		//float p = graph->nodeAvgSuccessProb[sta_index];
		float p_accumulated = p;
		int numberOfTransmissions = 1;
		for (numberOfTransmissions = 1; numberOfTransmissions <= MAX_RETRIES; numberOfTransmissions++){
			if (p_accumulated > 0.5){
				break;
			} else {
				p_accumulated = p_accumulated + (1 - p_accumulated) * p;
			}
		}
		int staId = (long) arrayGet(graph->staArray,sta_index);
		int ap = graph->associationVector[sta_index];
		double airtimeSum = graph->airtimeSum[sta_index] * S_GRAPH_MULTIPLIER;
		float expThroughput =  (packetSize * p_accumulated) / (airtimeSum * numberOfTransmissions);
		//printf("%d -> %d - ExpT: %f\n", staId, ap, expThroughput);
		return expThroughput;
	}
	return 0;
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
			int neighborIndex = neighbor - 1;
			int neighborId = (long) arrayGet(graph->staArray, neighborIndex);
			printf(" %d,", neighborId);
		}
		printf("\n");
	}
}

void checkNeighborsDebug(t_sgraph * graph) {

	//printf("Neighborhood:\n\n");
	for (int i = 0; i < graph->numberOfNodes; i++) {
		//printf("%d : ", i);
		int nodeId = (long) arrayGet(graph->staArray, i);
		for (int neighbor = (long) listBegin(graph->neighborhood[i]); neighbor; neighbor = (long) listNext(graph->neighborhood[i])) {
			int neighborIndex = neighbor - 1;
			int neighborId = (long) arrayGet(graph->staArray, neighborIndex);
			int found = 0;
			for (int neighNeibors = (long) listBegin(graph->neighborhood[neighborIndex]); neighNeibors; neighNeibors = (long) listNext(graph->neighborhood[neighborIndex])) {
				int neighNeiborsIndex = neighNeibors - 1;
				int neighNeiborsId = (long) arrayGet(graph->staArray, neighNeiborsIndex);
				if (neighNeiborsId == nodeId){
					found = 1;
					//printf("Node %d found in %d neighborhood\n", nodeId, neighborId);
				}
			}
			if (found == 0){
				printf("Node %d is a neighbor of %d but was not found in %d neighborhood\n", nodeId, neighborId, neighborId);
				exit(1);
			}
		}
		//printf("\n");
	}
}




