#include <string.h>
#include "sgraph.h"
#include "memory.h"
#include "simulationh2.h"
#include "errormodel.h"

t_sgraph * sGraphNew(t_array * staArray, t_array * apArray, int downlink, int aggregation) {

	t_sgraph * graph;
	int i;

	MALLOC(graph, sizeof(t_sgraph));
	graph->numberOfNodes = arrayLength(staArray) + arrayLength(apArray);

	graph->staArray = staArray;
	graph->apArray = apArray;
	graph->downlink = downlink;
	graph->aggregation = aggregation;

	graph->conflictThreshold = -82; //DEFAULT CONFLICT THRESHOLD
	//graph->conflictThreshold = -100;

	//printf("AP NUM: %d\n",  arrayLength(graph->apArray));
	MALLOC(graph->staNumPerAP, graph->numberOfNodes * sizeof(int));
	for (i = 0; i < graph->numberOfNodes; i++) graph->staNumPerAP[i] = -1;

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
	memset(graph->nodeTransProb, 0, sizeof(double) * graph->numberOfNodes);
	//for (i = 0; i < graph->numberOfNodes; i++) graph->nodeTransProb[i] = -1;

	MALLOC(graph->nodeAvgSuccessProb, graph->numberOfNodes * sizeof(double));
	for (i = 0; i < graph->numberOfNodes; i++) graph->nodeAvgSuccessProb[i] = -1;

	MALLOC(graph->nodeTransAttempts, graph->numberOfNodes * sizeof(int));
	for (i = 0; i < graph->numberOfNodes; i++) graph->nodeTransAttempts[i] = -1;
	//MALLOC(graph->neighborDisabled, numberOfNodes * sizeof(t_set *));
	//for (i = 0; i < numberOfNodes; i++) graph->neighborDisabled[i] = setNew();

	MALLOC(graph->changed_neighborhood_nodes, sizeof(int) * graph->numberOfNodes);
	memset(graph->changed_neighborhood_nodes, 0, sizeof(int) * graph->numberOfNodes);

	MALLOC(graph->neighborhoodMatrix, graph->numberOfNodes * sizeof(int *));
	for (i = 0; i < graph->numberOfNodes; i++) {
		MALLOC(graph->neighborhoodMatrix[i], graph->numberOfNodes * sizeof(int *));
		memset(graph->neighborhoodMatrix[i], 0, sizeof(int) * graph->numberOfNodes);
		/*for (int j = 0; j < graph->numberOfNodes; j++) {
			graph->neighborhoodMatrix[i][j] = 0;
		}*/
	}

	MALLOC(graph->interferenceMatrix, graph->numberOfNodes * sizeof(int *));
	for (i = 0; i < graph->numberOfNodes; i++) {
		MALLOC(graph->interferenceMatrix[i], graph->numberOfNodes * sizeof(int *));
		memset(graph->interferenceMatrix[i], 0, sizeof(int) * graph->numberOfNodes);
	}

	for (i = 0; i < arrayLength(graph->apArray); i++){
		int ap_id = (long) arrayGet(arrayGet(graph->apArray, i), 0);
		//printf("APID: %d\n", ap_id);
		int ap_ch = (long) arrayGet(arrayGet(graph->apArray, i), 1);
		graph->staNumPerAP[ap_id] = 0;
		graph->channelVector[ap_id] = ap_ch;
	}

	return(graph);
}

int isAP(t_sgraph * graph, int node){
	return (graph->staNumPerAP[node] >= 0);
}

long getSGraphUID(t_sgraph * graph, int apArraySize){
	long h = 4294967291;
	unsigned long sum = graph->associationVector[0] + 3;
	int base = (apArraySize + 3);
	for (int f = 0; f < graph->numberOfNodes; f++) {
		sum = sum * base + (graph->associationVector[f] + 3);
	}
	return sum % h;
}

long getAssocUIDIfChanged(t_sgraph * graph, int apArraySize, int staId, int apId){
	long h = 39887;
	unsigned long sum = graph->associationVector[0] + 3;
	int base = (apArraySize + 3);
	for (int f = 0; f < graph->numberOfNodes; f++) {
		if (f == staId){
			sum = sum * base + (apId + 3);
		} else {
			sum = sum * base + (graph->associationVector[f] + 3);
		}
	}
	return sum % h;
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

int isNeighborsById(t_sgraph * graph, int node1_id, int node2_id){
	return (graph->neighborhoodMatrix[node1_id][node2_id] == 1);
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

int checkConflict(t_graph * graph, int headL1, int headL2, int conflictThreshold){
	//#define CONFLICT_LIMIAR		(GRAPH_MULTIPLIER / 0.01)
	/*
	if ((graphGetCost(graph, headL1, headL2) < CONFLICT_LIMIAR) || 
	   (graphGetCost(graph, headL2, headL1) < CONFLICT_LIMIAR) || 
	   (graphGetCost(graph, headL2, tailL1) < CONFLICT_LIMIAR) || 
	   (graphGetCost(graph, headL1, tailL2) < CONFLICT_LIMIAR)) {
		   return 1;
	}
	*/
	/*if ((sGraphCheckLinkConflict(graph, headL1, headL2, conflictThreshold)) || 
	   (sGraphCheckLinkConflict(graph, headL2, headL1, conflictThreshold)) || 
	   (sGraphCheckLinkConflict(graph, headL2, tailL1, conflictThreshold)) || 
	   (sGraphCheckLinkConflict(graph, headL1, tailL2, conflictThreshold))) {
		   return 1;
	}*/
	if ((sGraphCheckLinkConflict(graph, headL1, headL2, conflictThreshold)) || 
	   (sGraphCheckLinkConflict(graph, headL2, headL1, conflictThreshold))) {
		   return 1;
	}
	return 0;
}

int is_below_signal_difference_threshold(t_graph * topoGraph, t_sgraph * graph, int sta_node, int interfering_node){
	return 1;
	int sta_ap = graph->associationVector[sta_node];
	double sta_signal = getLinkSignal(topoGraph, sta_node, sta_ap);

	double inter_n_signal = getLinkSignal(topoGraph, interfering_node, sta_ap);

	if ((sta_signal - inter_n_signal) < (3 * 8)){
		return 1;
	}
	//printf("%f vs %f -> Diff: %f\n", sta_signal, inter_n_signal, (sta_signal - inter_n_signal));
	return 0;
}

void sGraphSetNeighbors(t_sgraph * graph, int sta1, int sta2){
	if (graph->neighborhoodMatrix[sta1][sta2] == 0){
		listAdd(graph->neighborhood[sta1], (void *) (long) (sta2 + 1));
		listAdd(graph->neighborhood[sta2], (void *) (long) (sta1 + 1));
		graph->neighborhoodMatrix[sta1][sta2] = 1;
		graph->neighborhoodMatrix[sta2][sta1] = 1;
		//printf("%d and %d are neighbors\n",sta1, sta2);
	}
}

void sGraphDelNeighbor(t_sgraph * graph, int sta1, int sta2){
	if (graph->neighborhoodMatrix[sta1][sta2] == 1){
		listDel(graph->neighborhood[sta1], (void *) (long) (sta2 + 1));
		listDel(graph->neighborhood[sta2], (void *) (long) (sta1 + 1));
		graph->neighborhoodMatrix[sta1][sta2] = 0;
		graph->neighborhoodMatrix[sta2][sta1] = 0;
	}
}

void sGraphSetInterfering(t_sgraph * graph, int sta1, int sta2){
	if (graph->interferenceMatrix[sta1][sta2] == 0){
		listAdd(graph->interferingNodes[sta1], (void *) (long) (sta2 + 1));
		listAdd(graph->interferingNodes[sta2], (void *) (long) (sta1 + 1));
		graph->interferenceMatrix[sta1][sta2] = 1;
		graph->interferenceMatrix[sta2][sta1] = 1;
	}
}

void sGraphDelInterfering(t_sgraph * graph, int sta1, int sta2){
	if (graph->interferenceMatrix[sta1][sta2] == 1){
		listDel(graph->interferingNodes[sta1], (void *) (long) (sta2 + 1));
		listDel(graph->interferingNodes[sta2], (void *) (long) (sta1 + 1));
		graph->interferenceMatrix[sta1][sta2] = 0;
		graph->interferenceMatrix[sta2][sta1] = 0;
	}
}



void checkConflictingLinks(t_graph * topoGraph, t_sgraph * graph, int nodeOfInterest) {

	int channel = graph->channelVector[nodeOfInterest];

	if (!isAP(graph, nodeOfInterest)){
		for (int node2 = 0; node2 < graph->numberOfNodes; node2++) {
			if(!isAP(graph, node2)){
				if(node2 != nodeOfInterest && channel == graph->channelVector[node2] && graph->channelVector[node2] >= 0){ //If channels are different, no need to check
					//int ap1 = graph->associationVector[nodeOfInterest];
					int ap2 = graph->associationVector[node2]; //AP2 must have at least one node associated to it.
					if(ap2 >= 0){
						//int staOfInterestId = (long) arrayGet(graph->staArray,staOfInterest);
						//int sta2Id = (long) arrayGet(graph->staArray,sta2);
						if(checkConflict(topoGraph, nodeOfInterest, node2, graph->conflictThreshold)){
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
							//listAdd(graph->neighborhood[staOfInterest], (void *) (long) (sta2 + 1)); //Adds STA Index + 1 to avoid conflicting with zero pointer.
							//printf("%d LIST ADD: %d\n", arrayGet(graph->staArray,sta2), arrayGet(graph->staArray,staOfInterest));
							//listAdd(graph->neighborhood[sta2], (void *) (long) (staOfInterest + 1));
							sGraphSetNeighbors(graph, nodeOfInterest, node2);
						} else {
							if (is_below_signal_difference_threshold(topoGraph, graph, nodeOfInterest, node2)){
								sGraphSetInterfering(graph, nodeOfInterest, node2);
								//listAdd(graph->interferingNodes[staOfInterest], (void *) (long) (sta2 + 1));
								//listAdd(graph->interferingNodes[sta2], (void *) (long) (staOfInterest + 1));
							}
						}
					}
				}
			}
		}
	} else {
		for (int node2 = 0; node2 < graph->numberOfNodes; node2++) {
			if(isAP(graph, node2)){
				if(node2 != nodeOfInterest && channel == graph->channelVector[node2] && graph->channelVector[node2] >= 0){ //If channels are different, no need to check
					//int ap2 = graph->associationVector[node2]; 
					if(graph->staNumPerAP[node2] >= 0){ //AP2 must have at least one node associated to it.
						if(checkConflict(topoGraph, nodeOfInterest, node2, graph->conflictThreshold)){
							sGraphSetNeighbors(graph, nodeOfInterest, node2);
						} else {
							if (is_below_signal_difference_threshold(topoGraph, graph, nodeOfInterest, node2)){
								sGraphSetInterfering(graph, nodeOfInterest, node2);
							}
						}
					}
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

/*double getNodeTransmissionProbability(t_sgraph * graph, int node_index, t_link_params *** linksParams){
	if (graph->nodeTransProb[node_index] < 0){
		graph->nodeTransProb[node_index] = calculateNodeTransmissionProbability(graph, node_index, linksParams);
	}
	return graph->nodeTransProb[node_index];
}*/




double calculateSuccessProbability(t_graph * topoGraph, t_sgraph * graph, int node_index, t_array * state){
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
	double chunkSuccessRate = getLinkSuccessProbabilityWithInterference(topoGraph, noisePlusInterferenceIndBm, CHUNKSIZE, nid, ap, ErpOfdmRate54Mbps);
	return chunkSuccessRate;
}

double calculateSuccessProbabilityGivenSingleInterferer(t_graph * topoGraph, t_sgraph * graph, int nid, int ap, double noiseInW, int interferer){
	double noisePlusInterference = noiseInW + getLinkSignalInWatts(topoGraph, interferer, ap);
	double noisePlusInterferenceIndBm = wToDBm(noisePlusInterference);
	double chunkSuccessRate = getLinkSuccessProbabilityWithInterference(topoGraph, noisePlusInterferenceIndBm, CHUNKSIZE, nid, ap, ErpOfdmRate54Mbps);
	return chunkSuccessRate;
}

/*double calculateSuccessProbability3(t_graph * topoGraph, t_sgraph * graph, int nid, int ap, t_list * transmitting){
	double noisePlusInterference = dbmToW(NOISE);
	for (int transmitting_node_plus_one = (long) listBegin(transmitting); transmitting_node_plus_one; transmitting_node_plus_one = (long) listNext(transmitting)) {
		int transmitting_node = transmitting_node_plus_one - 1;
		noisePlusInterference += getLinkSignalInWatts(topoGraph, transmitting_node, ap);
	}
	double noisePlusInterferenceIndBm = wToDBm(noisePlusInterference);
	double chunkSuccessRate = getLinkSuccessProbabilityWithInterference(topoGraph, noisePlusInterferenceIndBm, CHUNKSIZE, nid, ap, ErpOfdmRate54Mbps);
	return chunkSuccessRate;
}*/

double calculateSuccessProbability5(t_graph * topoGraph, t_sgraph * graph, int origin_id, int destination_id, double noisePlusInterferenceInW, int isAck){
	double noisePlusInterferenceIndBm = wToDBm(noisePlusInterferenceInW);
	int chunk_length = 0;
	int mode = 0;
	if (isAck){
		chunk_length = ACKSIZE;
		mode = ErpOfdmRate24Mbps;
	} else {
		chunk_length = CHUNKSIZE;
		mode = ErpOfdmRate54Mbps;
	}
	double chunkSuccessRate = getLinkSuccessProbabilityWithInterference(topoGraph, noisePlusInterferenceIndBm, chunk_length, origin_id, destination_id, mode);
	return chunkSuccessRate;
}

/*double calculateSuccessProbability4(t_graph * topoGraph, t_sgraph * graph, int nid, int ap, double noiseInW, int * transmissionControl, int numInterferers){
	//double noisePlusInterference = dbmToW(NOISE);
	double noisePlusInterference = noiseInW;
	for (int i = 0; i < numInterferers; i++) {
		int n_aux = transmissionControl[i];
		if (n_aux > 0) {
			noisePlusInterference += getLinkSignalInWatts(topoGraph, abs(n_aux)-1, ap);
		}
	}
	double noisePlusInterferenceIndBm = wToDBm(noisePlusInterference);
	double chunkSuccessRate = getLinkSuccessProbabilityWithInterference(topoGraph, noisePlusInterferenceIndBm, CHUNKSIZE, nid, ap, ErpOfdmRate54Mbps);
	return chunkSuccessRate;
}*/

/*double calculateSuccessProbability2(t_graph * topoGraph, t_sgraph * graph, int node_index, t_array * transmissionControl){
	int nid = (long) arrayGet(graph->staArray, node_index);
	int ap = graph->associationVector[node_index];
	double noisePlusInterference = dbmToW(NOISE);
	for (int i = 0; i < arrayLength(transmissionControl); i++) {
		if ((long) arrayGet(transmissionControl, i) > 0) {
			noisePlusInterference += getLinkSignalInWatts(topoGraph, abs((long) arrayGet(transmissionControl, i))-1, ap);
		}
	}
	double noisePlusInterferenceIndBm = wToDBm(noisePlusInterference);
	double chunkSuccessRate = getLinkSuccessProbabilityWithInterference(topoGraph, noisePlusInterferenceIndBm, CHUNKSIZE, nid, ap, ErpOfdmRate54Mbps);
	return chunkSuccessRate;
}*/

double calculateSuccessProbabilityNoInterference(t_graph * topoGraph, t_sgraph * graph, int origin_nid, int destination_nid, int isAck){
	//int nid = (long) arrayGet(graph->staArray, node_index);
	//int ap = graph->associationVector[node_index];
	//double noisePlusInterference = dbmToW(NOISE);
	//double noisePlusInterferenceIndBm = wToDBm(noisePlusInterference);
	int chunk_length = 0;
	int mode = 0;
	if (isAck){
		chunk_length = ACKSIZE;
		mode = ErpOfdmRate24Mbps;
	} else {
		chunk_length = CHUNKSIZE;
		mode = ErpOfdmRate54Mbps;
	}
	
	double chunkSuccessRate = getLinkSuccessProbabilityWithInterference(topoGraph, NOISE, chunk_length, origin_nid, destination_nid, mode);
	//double chunkSuccessRate = getLinkSuccessProbabilityWithInterference(topoGraph, noisePlusInterferenceIndBm, CHUNKSIZE, nid, ap);
	//printf("ORIGIN=%d, DESTINATION=%d, CHUNKLENGTH=%d, SUCCESSRATE=%lf, MODE=%d\n", origin_nid, destination_nid, chunk_length, chunkSuccessRate, mode);
	return chunkSuccessRate;
}

double calculateTransmissionProbability(t_sgraph * graph, int node_index, t_array * state, t_link_params *** linksParams){
	double total = 1;
	//total *= getNodeTransmissionProbability(graph, node_index, linksParams);
	//printf(">>>>>>>> PT(%ld) <<<<<<<<\n",(long) arrayGet(graph->staArray, node_index));
	for (int interfering = (long) listBegin(graph->interferingNodes[node_index]); interfering; interfering = (long) listNext(graph->interferingNodes[node_index])) {
		int nindex = interfering - 1;
		int nid = (long) arrayGet(graph->staArray, nindex);
		//printf("Interfering=%d\n",nid);
		if ((long) arrayGet(state, nid) > 0) {
			if (graph->nodeTransProb[nid] > 0){
				total *= graph->nodeTransProb[nid];
				continue;
			}  
			double numeral = linksParams[nid][graph->associationVector[nindex]]->airtime;
			//double numeral = getNodeTransmissionProbability(graph, nindex, linksParams);
			//printf("numeral <- P(%d) [%f]\n", nid, getNodeTransmissionProbability(graph, nindex, linksParams));
			double neighborsSum = numeral;
			//printf("Neighbors=[");
			for (int neighbor = (long) listBegin(graph->neighborhood[nindex]); neighbor; neighbor = (long) listNext(graph->neighborhood[nindex])) {
				int neighborIndex = neighbor - 1;
				int neighborId = (long) arrayGet(graph->staArray, neighborIndex);
				if ((long) arrayGet(state, neighborId) < 0) {
				//if ((long) arrayGet(state, neighborId) <= 0 && isNeighborsById(graph, (long) arrayGet(graph->staArray, node_index), neighborId) == 0){
					//printf("neighborsSum <- P(%d) [%f]\n",neighborId, getNodeTransmissionProbability(graph, neighborIndex, linksParams));
					
					
					//arraySet(state, neighborId, (void *) (long) 0);

					//int neighborAp = graph->associationVector[neighborIndex];
					//neighborsSum += linksParams[neighborId][neighborAp]->airtime;
					//printf("%d, ",neighborId);
					neighborsSum += linksParams[neighborId][graph->associationVector[neighborIndex]]->airtime;

					//printf("neighborsSum + Airtime(%d) [%f]\n",neighborId, linksParams[neighborId][neighborAp]->airtime * S_GRAPH_MULTIPLIER);
					
					//neighborsSum += getNodeTransmissionProbability(graph, neighborIndex, linksParams);
				} else if ((long) arrayGet(state, neighborId) > 0) {
					//printf("Nodes %d and %d are neighbors and transmitting! Return zero!\n", nid, neighborId);
					return 0;
				}  
			}
			//printf("]\n");
			//float airtimeSum = graph->airtimeSum[nindex] * S_GRAPH_MULTIPLIER;
			//printf("total <- P(%d) [%f] / (1-%f) = %f\n", nid, numeral, neighborsSum, (numeral / (1-neighborsSum)));
			//if (numeral <= 0 || numeral > 1 || neighborsSum > 1 || neighborsSum < 0){
			//if (numeral <= 0 || numeral > 1 || (neighborsSum/airtimeSum) > 1 || (neighborsSum/airtimeSum) < 0){
				//printf("total <- P(%d) [%f] / (1-%f) = %f\n", nid, numeral, (neighborsSum/airtimeSum), (numeral / (1-(neighborsSum/airtimeSum))));
			//	if (neighborsSum > 1) neighborsSum = 1;
			//	exit(0);
			//}

			//graph->nodeTransProb[nid] = (numeral / neighborsSum);
			
			//total *= (numeral / (1-(neighborsSum/airtimeSum)));
			total *= (numeral / neighborsSum);
			//printf("Updated = %f\n",total);
			//total *= numeral;
		} /*else if ((long) arrayGet(state, nid) < 0){
			int foundEnabled = 0;
			for (int neighbor = (long) listBegin(graph->neighborhood[nindex]); neighbor; neighbor = (long) listNext(graph->neighborhood[nindex])) {
				int neighborIndex = neighbor - 1;
				int neighborId = (long) arrayGet(graph->staArray, neighborIndex);
				if ((long) arrayGet(state, neighborId) > 0) {
					foundEnabled = 1;
					break;
				}
			}
			if (foundEnabled == 0) {
				printf("Enabled neighbor not found!\n");
				//exit(1);
				return 0;
			}
		}*/
		
	}
	return total;
}

/*double calculateTransmissionProbability3(t_sgraph * graph, int node_index, t_list * transmitting, t_link_params *** linksParams){
	double total = 1;
	for (int transmitting_node_plus_one = (long) listBegin(transmitting); transmitting_node_plus_one; transmitting_node_plus_one = (long) listNext(transmitting)) {
		int transmitting_node = transmitting_node_plus_one - 1;
		//printf("Interfering=%d\n",nid);

		if (graph->nodeTransProb[transmitting_node] > 0){
			total *= graph->nodeTransProb[transmitting_node];
			continue;
		}

		double numeral = linksParams[transmitting_node][graph->associationVector[transmitting_node]]->airtime;

		//if(graph->p_trans_k[node_index][transmitting_node] > 0){
		//	total *= numeral/graph->p_trans_k[node_index][transmitting_node];
		//	continue;
		//}

		double neighborsSum = numeral;
		for (int neighbor = (long) listBegin(graph->neighborhood[transmitting_node]); neighbor; neighbor = (long) listNext(graph->neighborhood[transmitting_node])) {
			int neighborIndex = neighbor - 1;
			int neighborId = (long) arrayGet(graph->staArray, neighborIndex);
			if (!isNeighborsById(graph, neighborId, node_index)){
				neighborsSum += linksParams[neighborId][graph->associationVector[neighborIndex]]->airtime;
				//printf("%d, ",neighborId);
			}
			//}  
		}
		//printf("]\n");
		graph->nodeTransProb[transmitting_node] = (numeral / neighborsSum);
		//graph->p_trans_k[node_index][transmitting_node] = (numeral / neighborsSum);
		//graph->p_trans_k[node_index][transmitting_node] = neighborsSum;
		total *= graph->nodeTransProb[transmitting_node];
		//total *= numeral / graph->p_trans_k[node_index][transmitting_node];
		//printf("Updated = %f\n",total);
		
	}
	return total;
}*/

double calculateSTACycleConsideringTransmitter(t_sgraph * graph, int node_index, int interfererId, t_link_params *** linksParams){
	//printf("calculateSTACycleConsideringTransmitter: NID=%d, INTERFERER=%d", node_index, interfererId);
	if(isAP(graph, node_index)){
		double numeral = linksParams[interfererId][0]->airtime;
		double neighborsSum = numeral;
		//printf("Neighbors=[");
		for (int neighborIdPlusOne = (long) listBegin(graph->neighborhood[interfererId]); neighborIdPlusOne; neighborIdPlusOne = (long) listNext(graph->neighborhood[interfererId])) {
			int neighbor = neighborIdPlusOne - 1;
			//int neighborId = (long) arrayGet(graph->staArray, neighborIndex);
			if (!isNeighborsById(graph, neighbor, node_index)){
				neighborsSum += linksParams[neighbor][0]->airtime;
				//printf("%d, ",neighbor);
			} 
		}
		//printf("]\n");
		//printf("PPP__TTT=%lf", numeral / neighborsSum); 
		graph->nodeTransProb[interfererId] = (numeral / neighborsSum);
		return graph->nodeTransProb[interfererId];
	} else {
		double numeral = linksParams[interfererId][graph->associationVector[interfererId]]->airtime;
		double neighborsSum = numeral;
		//printf("Neighbors=[");
		for (int neighborIdPlusOne = (long) listBegin(graph->neighborhood[interfererId]); neighborIdPlusOne; neighborIdPlusOne = (long) listNext(graph->neighborhood[interfererId])) {
			int neighbor = neighborIdPlusOne - 1;
			//int neighborId = (long) arrayGet(graph->staArray, neighborIndex);
			if (!isNeighborsById(graph, neighbor, node_index)){
				neighborsSum += linksParams[neighbor][graph->associationVector[neighbor]]->airtime;
				//printf("%d, ",neighborId);
			} 
		}
		//printf("]\n");
		graph->nodeTransProb[interfererId] = (numeral / neighborsSum);
		return graph->nodeTransProb[interfererId];
	}
}

/*double calculateTransmissionProbability4(t_sgraph * graph, int node_index, int * transmissionControl, int numInterferers, t_link_params *** linksParams){
	double total = 1;
	//total *= getNodeTransmissionProbability(graph, node_index, linksParams);
	//printf(">>>>>>>> PT(%ld) <<<<<<<<\n",(long) arrayGet(graph->staArray, node_index));
	for (int k = 0; k < numInterferers; k++){
		int n_aux = transmissionControl[k];
		//printf("Interfering=%d\n",nid);
		if (n_aux > 0) {
			int nid = abs(n_aux)-1;
			//if(graph->p_trans_k[node_index][nid] > 0){
			//	total *= graph->p_trans_k[node_index][nid];
			//	continue;
			//}
			if (graph->nodeTransProb[nid] > 0){
				total *= graph->nodeTransProb[nid];
				continue;
			}
			// else if (graph->nodeTransProb[nid] < 0){
			//	return 0;
			//}
			double numeral = linksParams[nid][graph->associationVector[nid]]->airtime;

			double neighborsSum = numeral;
			//printf("Neighbors=[");
			//for (int l = k+1; l < arrayLength(transmissionControl); l++){
			//	int neighbor_id_that_is_interfering = abs((long) arrayGet(transmissionControl, l))-1;
			//	if(isNeighborsById(graph, nid, neighbor_id_that_is_interfering)){
			//		printf("%d, ",neighbor_id_that_is_interfering);
			//		neighborsSum += linksParams[neighbor_id_that_is_interfering][graph->associationVector[neighbor_id_that_is_interfering]]->airtime;
			//	}
			//}
			//printf("]\n");
			//printf("Neighbors=[");
			for (int neighborIdPlusOne = (long) listBegin(graph->neighborhood[nid]); neighborIdPlusOne; neighborIdPlusOne = (long) listNext(graph->neighborhood[nid])) {
				int neighbor = neighborIdPlusOne - 1;
				//int neighborId = (long) arrayGet(graph->staArray, neighborIndex);
				if (!isNeighborsById(graph, neighbor, node_index)){
					neighborsSum += linksParams[neighbor][graph->associationVector[neighbor]]->airtime;
					//printf("%d, ",neighborId);
				} 
			}
			//printf("]\n");
			graph->nodeTransProb[nid] = (numeral / neighborsSum);
			//graph->p_trans_k[node_index][nid] = (numeral / neighborsSum);
			total *= graph->nodeTransProb[nid];
			//printf("Updated = %f\n",total);
		}
	}
	return total;
}*/

/*double calculateTransmissionProbability2(t_sgraph * graph, int node_index, t_array * transmissionControl, t_link_params *** linksParams){
	double total = 1;
	//total *= getNodeTransmissionProbability(graph, node_index, linksParams);
	//printf(">>>>>>>> PT(%ld) <<<<<<<<\n",(long) arrayGet(graph->staArray, node_index));
	for (int k = 0; k < arrayLength(transmissionControl); k++){
		int nid = abs((long) arrayGet(transmissionControl, k))-1;
		//printf("Interfering=%d\n",nid);
		if ((long) arrayGet(transmissionControl, k) > 0) {
			//if(graph->p_trans_k[node_index][nid] > 0){
			//	total *= graph->p_trans_k[node_index][nid];
			//	continue;
			//}
			if (graph->nodeTransProb[nid] > 0){
				total *= graph->nodeTransProb[nid];
				continue;
			}
			// else if (graph->nodeTransProb[nid] < 0){
			//	return 0;
			//}
			double numeral = linksParams[nid][graph->associationVector[nid]]->airtime;

			double neighborsSum = numeral;
			//printf("Neighbors=[");
			//for (int l = k+1; l < arrayLength(transmissionControl); l++){
			//	int neighbor_id_that_is_interfering = abs((long) arrayGet(transmissionControl, l))-1;
			//	if(isNeighborsById(graph, nid, neighbor_id_that_is_interfering)){
			//		printf("%d, ",neighbor_id_that_is_interfering);
			//		neighborsSum += linksParams[neighbor_id_that_is_interfering][graph->associationVector[neighbor_id_that_is_interfering]]->airtime;
			//	}
			//}
			//printf("]\n");
			//printf("Neighbors=[");
			for (int neighbor = (long) listBegin(graph->neighborhood[nid]); neighbor; neighbor = (long) listNext(graph->neighborhood[nid])) {
				int neighborIndex = neighbor - 1;
				int neighborId = (long) arrayGet(graph->staArray, neighborIndex);
				//if (neighborId == node_index) {
					//graph->nodeTransProb[nid] = -1; //-1 means that prob is 0, 0 means that prob was not saved yet
				//	printf("ERROR: Should not be a neighbor!\n"); //This case should never happen!
				//	exit(0);
				//	return 0;
				//} else {
				if (!isNeighborsById(graph, neighborId, node_index)){
					neighborsSum += linksParams[neighborId][graph->associationVector[neighborIndex]]->airtime;
					//printf("%d, ",neighborId);
				}
				//}  
			}
			//printf("]\n");
			graph->nodeTransProb[nid] = (numeral / neighborsSum);
			//graph->p_trans_k[node_index][nid] = (numeral / neighborsSum);
			total *= graph->nodeTransProb[nid];
			//printf("Updated = %f\n",total);
		}
	}
	return total;
}*/

/*int checkValidCombination2(t_sgraph * sgraph, t_array * transmissionControl, int limit){
	int n1 = (long) arrayGet(transmissionControl, limit - 1);
	if (n1 > 0){
		for(int j = limit - 2; j >= 0; j--){
			//if (i == j) continue;
			int n2 = (long) arrayGet(transmissionControl, j);
			if (n2 > 0 && isNeighborsById(sgraph, abs(n1)-1, abs(n2)-1)){ //Both neighbors are enabled
				//printf("Invalid Combination: ");
				//for (int k = 0 ; k < arrayLength(transmissionControl);k++){
				//	int id = (long) arrayGet(transmissionControl, k);
				//	if ((long) arrayGet(transmissionControl, k) > 0){
				//		printf("%d, ",abs(id)-1);
				//	} else {
				//		printf("%d, ",(abs(id)-1)*-1);
				//	}
				//}
				//printf(" - %d and %d are neighbors and enabled!", abs(n1)-1, abs(n2)-1);
				//printf("\n");
				return 0;
			}
		}
	}
	return 1;
}*/

/*int checkValidCombination(t_sgraph * sgraph, t_array * transmissionControl, int limit){
	//if (limit == 0) limit = arrayLength(transmissionControl);
	//limit = arrayLength(transmissionControl);
	
	for(int i = 0; i < limit; i++){
		int n1 = (long) arrayGet(transmissionControl, i);
		if (n1 > 0){
			for(int j = i+1; j < limit; j++){
				//if (i == j) continue;
				int n2 = (long) arrayGet(transmissionControl, j);
				if (n2 > 0 && isNeighborsById(sgraph, abs(n1)-1, abs(n2)-1)){ //Both neighbors are enabled
					//printf("Invalid Combination: ");
					//for (int k = 0 ; k < arrayLength(transmissionControl);k++){
					//	int id = (long) arrayGet(transmissionControl, k);
					//	if ((long) arrayGet(transmissionControl, k) > 0){
					//		printf("%d, ",abs(id)-1);
					//	} else {
					//		printf("%d, ",(abs(id)-1)*-1);
					//	}
					//}
					//printf(" - %d and %d are neighbors and enabled!", abs(n1)-1, abs(n2)-1);
					//printf("\n");
					return 0;
				}
			}
		} else {
			int foundNeighborInFuture = 0;
			int foundEnabledNeighbor = 0;
			for(int j = 0; j < arrayLength(transmissionControl); j++){
				int n2 = (long) arrayGet(transmissionControl, j);
				if (j >= limit){
					if (n2 < 0 && isNeighborsById(sgraph, abs(n1)-1, abs(n2)-1)){
						foundNeighborInFuture = 1;
						break;
					}
				}
				if (n2 > 0 && isNeighborsById(sgraph, abs(n1)-1, abs(n2)-1)){
					foundEnabledNeighbor = 1;
					break;
				}
			}

			if (foundNeighborInFuture == 0 && foundEnabledNeighbor == 0){
				//printf("Invalid Combination: ");
				//for (int k = 0 ; k < arrayLength(transmissionControl);k++){
				//	int id = (long) arrayGet(transmissionControl, k);
				//	if ((long) arrayGet(transmissionControl, k) > 0){
				//		printf("%d, ",abs(id)-1);
				//	} else {
				//		printf("-%d, ",(abs(id)-1));
				//	}
				//}
				printf(" >> %d has no neighbors enabled!", abs(n1)-1);
				printf("\n");
				return 0;
			}
		}
	}
	//printf("Valid Combination: ");
	//for (int k = 0 ; k < arrayLength(transmissionControl);k++){
	//	int id = (long) arrayGet(transmissionControl, k);
	//	if ((long) arrayGet(transmissionControl, k) > 0){
	//		printf("%d, ",abs(id)-1);
	//	} else {
	//		printf("%d, ",(abs(id)-1)*-1);
	//	}
	//}
	//printf("\n");
	return 1;
}*/

/*void generateTransmissionCombinations(t_sgraph * sgraph, t_array * transmissionControl, int index, t_list * validCombinations){
	//if (index == 1) generateTransmissionCombinations(sgraph, transmissionControl, index + 1, validCombinations);
	int max = 2;
	if (index == 1) max = 1;
	for (int i = 0; i < max ; i++){
		//printf("Idx: %d , I value: %d\n", index, i);
		//if (checkValidCombination(sgraph, transmissionControl, index)){ 
		if (i == 0 || checkValidCombination2(sgraph, transmissionControl, index)){ // Disable second restriction (at least one neighbor must be transmitting)
		//if (i == 0 || checkValidCombination(sgraph, transmissionControl, index)){
			if (index < arrayLength(transmissionControl)){
				generateTransmissionCombinations(sgraph, transmissionControl, index + 1, validCombinations);
			} else {
				t_array * combination = arrayNew(arrayLength(transmissionControl));
				arrayCopy(combination, transmissionControl);
				listAdd(validCombinations, combination);

				//printf("Saving Combination: ");
				//for (int k = 0 ; k < arrayLength(transmissionControl);k++){
				//	int id = (long) arrayGet(transmissionControl, k);
				//	if ((long) arrayGet(transmissionControl, k) > 0){
				//		printf("%d, ",abs(id)-1);
				//	} else {
				//		printf("%d, ",(abs(id)-1)*-1);
				//	}
				//}
				//printf("\n");
				
			}

		//long a = ((long) arrayGet(transmissionControl, index))
		}
		arraySet(transmissionControl, index - 1, (void *) (long) (((long) arrayGet(transmissionControl, index - 1)) * -1));
		//
		//printf("Combination: ");
		//for (int k = 0 ; k < arrayLength(transmissionControl);k++){
		//	int id = (long) arrayGet(transmissionControl, k);
		//	if ((long) arrayGet(transmissionControl, k) > 0){
		//		printf("%d, ",abs(id)-1);
		//	} else {
		//		printf("%d, ",(abs(id)-1)*-1);
		//	}
		//}		
		//printf("\n");
		
		//printf("Post Combination: ");
		//for (int k = 0 ; k < arrayLength(transmissionControl);k++){
		//	int id = (long) arrayGet(transmissionControl, k);
		//	if ((long) arrayGet(transmissionControl, k) > 0){
		//		printf("%d, ",abs(id)-1);
		//	} else {
		//		printf("%d, ",(abs(id)-1)*-1);
		//	}
		//}		
		//printf("\n");
	}
	//arraySet(transmissionControl, index, (void *) (long) (((long) arrayGet(transmissionControl, index)) * -1));
}*/

/*double calculateProbability_old(t_graph * topoGraph, t_sgraph * graph, int sta_index, t_link_params *** linksParams){
	double weightedProbability = 0;
	double weightsSum = 0;
	int staId = (long) arrayGet(graph->staArray, sta_index);
	int ap = graph->associationVector[sta_index];


	double success_prob_without_interference = calculateSuccessProbabilityNoInterference(topoGraph, graph, staId, ap, 0);
	//printf("SuccProbNoInterference=%f\n", success_prob_without_interference);
	if (success_prob_without_interference < 0.01){
		//printf("IS ZERO!\n");
		return 0.0;
	}

	int interferingNodesNumber = listLength(graph->interferingNodes[sta_index]);
	if (interferingNodesNumber <= 0){
		return success_prob_without_interference;
	}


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


	//printf("Marked: [");
	//for (int i = 0 ; i < arrayLength(marked_clusters);i++){
	//	printf("%ld, ", (long) arrayGet(marked_clusters, i));
	//}
	//printf("]\n");

	t_list * validCombinations = listNew();
	generateTransmissionCombinations(graph, transmissionControl, 1, validCombinations);

	//printf("Valid combinations: %d\n",listLength(validCombinations));
	t_array * state = arrayNew(graph->numberOfNodes);
	arrayClear(state);

	double success_no_interference = 0;

	t_array * combination;
	int first_comb = 1;
	for (combination = listBegin(validCombinations); combination; combination = listNext(validCombinations)){
		//printf("Calculating Combination Probability: [");
		for (int k = 0 ; k < arrayLength(combination);k++){
			int id = (long) arrayGet(combination, k);
			if ((long) arrayGet(combination, k) > 0){
				//printf("%d, ",abs(id)-1);
				arraySet(state, abs(id)-1, (void *) (long) 1);
			} else {
				//printf("-%d, ",(abs(id)-1));
				arraySet(state, abs(id)-1, (void *) (long) -1);
			}
		}

		if (first_comb == 1){
			first_comb = 0;
			//success_no_interference = calculateSuccessProbability(topoGraph, graph, sta_index, state);
			success_no_interference = calculateSuccessProbabilityNoInterference(topoGraph, graph, staId, ap, 0);
			//float t_p = (1/(float) (interferingNodesNumber + 1));
			//weightedProbability += t_p  * t_s;
			//weightsSum += t_p;
			//printf("> PS No Interference(%d) = %f\n", staId, success_no_interference);
			if (interferingNodesNumber <= 0){
				return success_no_interference;
			}
			continue;
		}

		//printf("]\n");
		//printf("] ->");
		double t_p = calculateTransmissionProbability(graph, sta_index, state, linksParams); //Can be stored to reduce overhead?
		//printf("%ld Transmission Probability: %f\n", (long) arrayGet(graph->staArray, sta_index), t_p);
		//printf(" Transmission Probability: %f\n", t_p);
		//if (t_p > 0 && t_p < 1){
		if (t_p > 0){
			//printf("Transmission Probability: %f\n", t_p);
			//Calculate success probability
			double t_s = calculateSuccessProbability(topoGraph, graph, sta_index, state);
			//printf("> PS(%d) [%f]\n", staId, t_s);
			//printf("> Pweighted [%f] + PT(Interfering) [%f] * PS(%d) [%f] = %f\n", weightedProbability, t_p, staId, t_s, t_p * t_s);
			weightedProbability += t_p * t_s;
			weightsSum += t_p;
			//weightedProbability += t_s;
			//weightsSum += 1;
		} 
		///else if (t_p == 1) {
		//	//if (interferingNodesNumber > 0){
		//		t_p = (1/(float) (interferingNodesNumber + 1));
		//		//float t_s = calculateSuccessProbability(topoGraph, graph, sta_index, state);
		//		//printf("> Pweighted [%f] + PT(Interfering) [%f] * PS(%d) [%f] = %f\n", weightedProbability, t_p, staId, t_s, t_p * t_s);
		//		//weightedProbability += t_p  * t_s;
		//		//weightsSum += t_p;
		//		//t_p = 0;
		//		//float t_s = 0;
		//		//weightedProbability += t_p  * t_s;
		//		//weightsSum += t_p;
		//	//} else {
		//		float t_s = calculateSuccessProbability(topoGraph, graph, sta_index, state);
		//		printf("> Pweighted [%f] + PT(Interfering) [%f] * PS(%d) [%f] = %f\n", weightedProbability, t_p, staId, t_s, t_p * t_s);
		//		weightedProbability += t_p  * t_s;
		//		weightsSum += t_p;
		//	//}
		//}
		//arrayClear(state);
		arrayFree(combination);
	}

	

	double final_p = 0;
	if (interferingNodesNumber > 0){
		//float non_interference_p = (1/(float) (interferingNodesNumber + 1));
		//final_p = (non_interference_p * success_no_interference + (1-non_interference_p) * (weightedProbability/weightsSum));
		final_p = (weightedProbability/weightsSum);
		//printf("success_no_interference=%f weightedProbability/weightsSum=%f\n", success_no_interference, (weightedProbability/weightsSum));
		//final_p = (non_interference_p * success_no_interference + weightedProbability/weightsSum));
	} else {
		final_p = success_no_interference;
	}

	//float final_p = success_no_interference;	

//	
//	//sGraphPrint(graph);
//	//checkNeighborsDebug(graph);
//	int remainingPossibilities = 1;
//	while(remainingPossibilities){
//		remainingPossibilities = 0;
//		//printf("%d\n",j);
//		// Set 1 in the nodes that are transmitting
//		
//		if (checkValidCombination(graph, transmissionControl)){
//		
//		//printf("Combination: ");
//			for (int k = 0 ; k < arrayLength(transmissionControl);k++){
//				int id = (long) arrayGet(transmissionControl, k);
//				if ((long) arrayGet(transmissionControl, k) > 0){
//					//printf("%d, ",abs(id)-1);
//					arraySet(state, abs(id)-1, (void *) (long) 1);
//					//printf("Setting position %d to 1\n", abs(id)-1);
//				} else {
//					//printf("%d, ",(abs(id)-1)*-1);
//					arraySet(state, abs(id)-1, (void *) (long) -1);
//				}
//			}
//			//printf("\n");
//
//			//sGraphPrint(graph);
//		
//			//Calculates probabilities
//			float t_p = calculateTransmissionProbability(graph, sta_index, state, linksParams); //Can be stored to reduce overhead?
//			//printf("Transmission Probability: %f\n", t_p);
//			if (t_p > 0){
//				//printf("Transmission Probability: %f\n", t_p);
//				//Calculate success probability
//				float t_s = calculateSuccessProbability(topoGraph, graph, sta_index, state);
//				//printf("> Pweighted [%f] + PT(Interfering) [%f] * PS(%d) [%f] = %f\n", weightedProbability, t_p, staId, t_s, t_p * t_s);
//				weightedProbability += t_p * t_s;
//				weightsSum += t_p;
//			}
//		}
//
	//	for(int j = interferingNodesNumber; j > 0; j--){
	//		//printf("%ld, ", (long) arrayGet(transmissionControl, j));
	//		int n = (long) arrayGet(transmissionControl, j);
	//		if (n < 0){
	//			arraySet(transmissionControl, j, (void *) (long) (((long) arrayGet(transmissionControl, j)) * -1)); //Enable
	//			remainingPossibilities = 1;
	//			break;
	//		} else {
	//			arraySet(transmissionControl, j, (void *) (long) (((long) arrayGet(transmissionControl, j)) * -1)); // Disable
	//		}
	//	}
	//	arrayClear(state);
	//}
	

	//if (weightsSum == 0){
	//	printf("Error? %d Numerator: %f / Denominator: %f\n", staId, weightedProbability, weightsSum);
	//	exit(0);
	//}
	//if (weightsSum != 1){
	//	printf("Error? %d Numerator: %f / Denominator: %f\n", staId, weightedProbability, weightsSum);
	//	exit(0);
	//}

	memset(graph->nodeTransProb, 0, sizeof(double) * graph->numberOfNodes);
	
	arrayFree(state);
	arrayFree(transmissionControl);
	listFree(validCombinations);
	free(combination);
	free(validCombinations);
	free(transmissionControl);
	free(state);
	//printf("Final=%f",(weightedProbability/weightsSum)*(1/(float) (interferingNodesNumber + 1)));
	//return (weightedProbability/weightsSum)*(1/(float) (interferingNodesNumber + 1));
	//printf("Final=%f",(weightedProbability/weightsSum));
	//return (weightedProbability/weightsSum);
	//printf("Final=%f", final_p);
	return final_p;
}*/

/*void getCalculateProbInCombination(t_graph * topoGraph, t_sgraph * graph, double * single_interference_node_succ_prob, int sta_index, int nid, int ap, double noisePlusIntInW, t_link_params *** linksParams, int start, int * transmissionControl, int interferingNodesNumber, int isZeroSuccessProb, double * weightedProbability, double * weightsSum, double * minimumInterferenceForZero, double t_p){
	int valid;
	int isZeroSuccessProbAux = isZeroSuccessProb;
	double interference_sta = 0;
	double tp_aux = 0;
	//if(start != 0)
	//printf("noise %f", noisePlusIntInW);
	//double minimumInterferenceForZero = -1;
	//printf("%f minimumInterferenceForZero is %f", noisePlusIntInW, (*minimumInterferenceForZero));
	for(int i = start; i < interferingNodesNumber; i++){
		valid = 1;
		int n_aux = transmissionControl[i];
		if(n_aux < 0){
			int n1 = abs(n_aux)-1;
			transmissionControl[i] = transmissionControl[i] * -1;
			//printf("Possibility: [");
			//for (int z = 0 ; z < interferingNodesNumber; z++){
			//	int id = transmissionControl[z];
			//	if (id > 0){
			//		printf("%d, ",abs(id)-1);
			//	} else {
			//		printf("-%d, ",(abs(id)-1));
			//	}
			//}
			printf("]\n");
			if (start != 0){
				for (int j = 0; j < i; j++){
						//printf("N2=%d\n", abs(n2)-1);
						//printf("Are %d and %d neighbors?", n1, n2);
						//n_aux = (long) arrayGet(transmissionControl, k);
						n_aux = transmissionControl[j];
						if (n_aux > 0){
							int n2 = abs(n_aux)-1;
							if(isNeighborsById(graph, n1, n2)){
								//printf("%d and %d are neighbors", n1, n2);
								valid = 0;
								break;
							}
						}
				}
			}
			if (valid){
				//printf("Calculating prob of: [");
				//for (int z = 0 ; z < interferingNodesNumber; z++){
				//	int id = transmissionControl[z];
				//	if (id > 0){
				//		printf("%d, ",abs(id)-1);
				//	} else {
				//		printf("-%d, ",(abs(id)-1));
				//	}
				//}
				
				interference_sta = getLinkSignalInWatts(topoGraph, n1, ap);
				noisePlusIntInW += interference_sta;

				if(graph->nodeTransProb[nid] == 0){
					//printf("Cycle for %d: %f", nid, calculateSTACycleConsideringTransmitter(graph, sta_index, n1, linksParams));
					tp_aux = t_p * calculateSTACycleConsideringTransmitter(graph, sta_index, n1, linksParams);
				} else {
					tp_aux = t_p * graph->nodeTransProb[nid];
				}
				
				//double total_aux = calculateTransmissionProbability4(graph, sta_index, transmissionControl, interferingNodesNumber, linksParams);
				//double t_p = 1;
				//isZeroSuccessProbAux = 1;
				double t_s = 0;
				if ((start == 0)){
					t_s = single_interference_node_succ_prob[n1];
				} else {
					if (!(isZeroSuccessProbAux == 1)){
						//t_s = calculateSuccessProbability4(topoGraph, graph, nid, ap, noisePlusIntInW, transmissionControl, interferingNodesNumber);
						if(!(noisePlusIntInW >= (*minimumInterferenceForZero))){
							t_s = calculateSuccessProbability5(topoGraph, graph, nid, ap, noisePlusIntInW, 0);
							if (t_s == 0){
								(* minimumInterferenceForZero) = noisePlusIntInW;
								//printf("%f minimumInterferenceForZero is %f\n", noisePlusIntInW, (*minimumInterferenceForZero));
								isZeroSuccessProbAux = 1; // Other sets with these interferers will have a zero probability
							}
						} // else {
						//	//printf("Skipping, since noise+int is greater or equals than minimumInterferenceForZero\n");
						//}
						

					}// else {
					 //	printf("Skipping PS");
					//}
				}
				//(*weightedProbability) = (*weightedProbability) + t_p * t_s;
				//(*weightsSum) = (*weightsSum) + t_p;

				(*weightedProbability) = (*weightedProbability) + tp_aux * t_s;
				(*weightsSum) = (*weightsSum) + tp_aux;

				//printf("] P_T=%lf P_S=%lf noise=%f\n ", tp_aux, t_s, wToDBm(noisePlusIntInW));
				//printf("] P_T=%lf P_S=%lf\n ", tp_aux, t_s);
				getCalculateProbInCombination(topoGraph, graph, single_interference_node_succ_prob, sta_index, nid, ap, noisePlusIntInW, linksParams, i + 1, transmissionControl, interferingNodesNumber, isZeroSuccessProbAux, weightedProbability, weightsSum, minimumInterferenceForZero, tp_aux);
			}	
			transmissionControl[i] = transmissionControl[i] * -1;
			isZeroSuccessProbAux = isZeroSuccessProb;
			noisePlusIntInW -= interference_sta;
			interference_sta = 0;
		}
	}
	return;
}*/

double calculateAccProb(t_sgraph * graph, double p, int sta_index){
	double p_accumulated = p;
	int numberOfTransmissions = 1;
	for (numberOfTransmissions = 1; numberOfTransmissions <= MAX_RETRIES; numberOfTransmissions++){
		if (p_accumulated > PROB_THRESHOLD){
			break;
		} else {
			p_accumulated = p_accumulated + (1 - p_accumulated) * p;
		}
	}
	graph->nodeAvgSuccessProb[sta_index] = p_accumulated;
	graph->nodeTransAttempts[sta_index] = numberOfTransmissions;
	return p_accumulated;
}

double calculateProbability(t_graph * topoGraph, t_sgraph * graph, int sta_index, t_link_params *** linksParams, int isDownlink, int isAck){
	//return 1;
	//int staId = (long) arrayGet(graph->staArray, sta_index);
	//print(sta_index);
	
	//printf("SuccProbNoInterference=%f\n", success_prob_without_interference);
	int node_index;
	if(isDownlink){
		node_index = graph->associationVector[sta_index];
	} else {
		node_index = sta_index;
	}

	int nid = (long) arrayGet(graph->staArray, sta_index);
	int ap = graph->associationVector[sta_index];

	int origin_nid, destination_nid;
	if(isDownlink){
		destination_nid = nid;
		origin_nid = ap;
	} else {
		destination_nid = ap;
		origin_nid = nid;
	}

	double success_prob_without_interference = calculateSuccessProbabilityNoInterference(topoGraph, graph, origin_nid, destination_nid, isAck);
	
	int interferingNodesNumber = listLength(graph->interferingNodes[node_index]);
	if (interferingNodesNumber == 0){
		//printf("Probability No Interference for %d -> %d is %f\n", origin_nid, destination_nid, success_prob_without_interference);
		//return calculateAccProb(graph, success_prob_without_interference, sta_index);
		return success_prob_without_interference;
	}

	if (success_prob_without_interference < 0.01){
		//printf("IS ZERO!\n");
		//printf("Probability for %d=%f\n", staId, 0.0);
		return 0;
		//return calculateAccProb(graph, 0, sta_index);
	}

	//printf("[]"); 
	//printf("> PS(%d) [%f]\n", staId, success_prob_without_interference);

	//printf("Calculate Probability of node %d\n", staId);
	//printf("Node %d has %d interfering nodes\n", staId, interferingNodesNumber);

	int * transmissionControl;
	MALLOC(transmissionControl, interferingNodesNumber * sizeof(double));

	double * single_interference_node_succ_prob;
	MALLOC(single_interference_node_succ_prob, interferingNodesNumber * sizeof(double));

	//int debug = 0;

	//if(sta_index == 27){
	//	debug = 1;
	//}
	

	int chunk_length = 0;
	int mode = 0;
	if (isAck){
		chunk_length = ACKSIZE;
		mode = ErpOfdmRate24Mbps;
	} else {
		chunk_length = CHUNKSIZE;
		mode = ErpOfdmRate54Mbps;
	}

	
	//printf("Origin:%d, Dest:%d\n", origin_nid, destination_nid);

	double noiseInW = dbmToW(NOISE);

	double * interference_at_destination_by_interferer;
	MALLOC(interference_at_destination_by_interferer, sizeof(double) * interferingNodesNumber);
	for (int i = 0; i < interferingNodesNumber; i++) interference_at_destination_by_interferer[i] = -1;
	//memset(interference_at_destination_by_interferer, 0, sizeof(double) * interferingNodesNumber);
	double minimumInterferenceForZero = INT32_MAX;

	int counter_of_interferers_that_lead_to_zero_succ_prob = 0;
	//arraySet(transmissionControl, 0, (void *) (long) staId + 1);
	int idx = 0;
	//printf("Interfering with %d:[", origin_nid);
	for (int interferingNodeIdPlusOne = (long) listBegin(graph->interferingNodes[node_index]); interferingNodeIdPlusOne; interferingNodeIdPlusOne = (long) listNext(graph->interferingNodes[node_index])) {
		int interferingNodeId = interferingNodeIdPlusOne - 1;

		interference_at_destination_by_interferer[idx] = getLinkSignalInWatts(topoGraph, interferingNodeId, destination_nid);
		double noisePlusInterference = noiseInW + interference_at_destination_by_interferer[idx];
		double noisePlusInterferenceIndBm = wToDBm(noisePlusInterference);
		double single_interferer_prob_s = getLinkSuccessProbabilityWithInterference(topoGraph, noisePlusInterferenceIndBm, chunk_length, origin_nid, destination_nid, mode);

		//double single_interferer_prob_s = calculateSuccessProbabilityGivenSingleInterferer(topoGraph, graph, nid, ap, noiseInW, interferingNodeId);

		//single_interference_node_succ_prob[interferingNodeId] = single_interferer_prob_s;
		single_interference_node_succ_prob[idx] = single_interferer_prob_s;
		if(single_interferer_prob_s == 0){
			counter_of_interferers_that_lead_to_zero_succ_prob++;
			if(noisePlusInterference < minimumInterferenceForZero){
				minimumInterferenceForZero = noisePlusInterference;
			}
		} 

		//printf("%d, ", interferingNodeId);
		//arraySet(transmissionControl, idx, (void *) (long) ((interferingNodeIdPlusOne)));
		transmissionControl[idx] = interferingNodeIdPlusOne * -1;
		//arraySet(transmissionControl2, idx - 1, (void *) (long) ((interferingNodeIdPlusOne - 1)));
		idx += 1;
	}
	//printf("]\n");
	//int i = interferingNodesNumber - 1;
	
	if(counter_of_interferers_that_lead_to_zero_succ_prob == interferingNodesNumber){
		//exit(1);
		//printf("All leads to zero prob\n");
		return 0;
		//return calculateAccProb(graph, 0, sta_index);
	}

	double weightedProbability = 0;
	double weightsSum = 0;

	//printf("interferingNodesNumber=%d",interferingNodesNumber);

	int * stack;
	MALLOC(stack, sizeof(int) * interferingNodesNumber);
	//memset(stack, 0, sizeof(int) * interferingNodesNumber);

	double * t_p;
	MALLOC(t_p, sizeof(double) * interferingNodesNumber);
	//memset(t_p, 0, sizeof(double) * interferingNodesNumber);
	

	
	int valid = 0;
	//int isZeroSuccessProbAux = isZeroSuccessProb;
	//double interference_sta = 0;
	//double tp_aux = 0;
	double noisePlusIntInW = noiseInW;
	//if(start != 0)
	//printf("noise %f", noisePlusIntInW);

	//printf("%f minimumInterferenceForZero is %f", noisePlusIntInW, (*minimumInterferenceForZero));
	int top = 0;
	int i = 0;
	//int count = 0;
	//stack[++top] = i;
	while (top >= 0){
		while (i < interferingNodesNumber){
			/*count++;
			if(count > 100){
				exit(0);
			}*/
			//We assume that i is transmitting from now on
			valid = 1;
			int n_aux = transmissionControl[i];
			//if (n_aux > 0){
				int n1 = abs(n_aux)-1;
				//transmissionControl[i] = abs(transmissionControl[i]); //Set as transmitting
				/*printf("Possibility: [");
				for (int z = 0 ; z < interferingNodesNumber; z++){
					int id = transmissionControl[z];
					if (id > 0){
						printf("%d, ",abs(id)-1);
					} else {
						printf("-%d, ",(abs(id)-1));
					}
				}
				printf("]\n");*/
				if (top > 0){ //If only one STA is transmitting we do not need to check neighbors
		
					for (int z = 0; z < i; z++){
						//printf("N2=%d\n", abs(n2)-1);
						//printf("Are %d and %d neighbors?", n1, n2);
						//n_aux = (long) arrayGet(transmissionControl, k);
						n_aux = transmissionControl[z];
						if (n_aux > 0){
							int n2 = abs(n_aux)-1;
							if(isNeighborsById(graph, n1, n2)){
								//printf("%d and %d are neighbors", n1, n2);
								valid = 0;
								break;
							}
						}
					}
				}
				/*printf("Calculating prob of: [");
				for (int z = 0 ; z < interferingNodesNumber; z++){
					int id = transmissionControl[z];
					if (id > 0){
						printf("%d, ",abs(id)-1);
					} else {
						printf("-%d, ",(abs(id)-1));
					}
				}
				//printf("]\n");
				printf("]i=%d top=%d\n ", i, top);*/
				if (valid){
					transmissionControl[i] = abs(transmissionControl[i]); //Set as transmitting
					/*printf("Calculating prob of: [");
					for (int z = 0 ; z < interferingNodesNumber; z++){
						int id = transmissionControl[z];
						if (id > 0){
							printf("%d, ",abs(id)-1);
						} else {
							printf("-%d, ",(abs(id)-1));
						}
					}*/
					//printf("\n");

					if(interference_at_destination_by_interferer[i] == -1){
						interference_at_destination_by_interferer[i] = getLinkSignalInWatts(topoGraph, n1, destination_nid);
					}
					//interference_sta = 
					noisePlusIntInW += interference_at_destination_by_interferer[i];
					double total_aux;
					if(top > 0){
						//if(graph->nodeTransProb[nid] == 0){
							//printf("Cycle for %d: %f", nid, calculateSTACycleConsideringTransmitter(graph, sta_index, n1, linksParams));
							total_aux = t_p[top - 1] * calculateSTACycleConsideringTransmitter(graph, origin_nid, n1, linksParams);
						//} else {
						//	total_aux = t_p[top - 1] * graph->nodeTransProb[nid];
						//}
					} else {
						//if(graph->nodeTransProb[nid] == 0){
							total_aux = calculateSTACycleConsideringTransmitter(graph, origin_nid, n1, linksParams);
						/*} else {
							total_aux = graph->nodeTransProb[nid];
						}*/
					}
					
					//double total_aux = calculateTransmissionProbability4(graph, sta_index, transmissionControl, interferingNodesNumber, linksParams);
					//double t_p = 1;
					//isZeroSuccessProbAux = 1;
					double t_s = 0;
					if (top == 0){
						//t_s = single_interference_node_succ_prob[n1];
						t_s = single_interference_node_succ_prob[i];
						//printf("STA %d Single interferer success prob=%lf", sta_index, t_s);
					} else {
						//if (!(isZeroSuccessProbAux == 1)){
							//t_s = calculateSuccessProbability4(topoGraph, graph, nid, ap, noiseInW, transmissionControl, interferingNodesNumber);
							if(!(noisePlusIntInW >= minimumInterferenceForZero)){
								t_s = calculateSuccessProbability5(topoGraph, graph, origin_nid, destination_nid, noisePlusIntInW, isAck);
								if (t_s == 0){
									minimumInterferenceForZero = noisePlusIntInW;
									//printf("%f minimumInterferenceForZero is %f\n", noisePlusIntInW, (*minimumInterferenceForZero));
									//isZeroSuccessProbAux = 1; // Other sets with these interferers will have a zero probability
								}
							} /*else {
								printf("Skipping, since noise+int is greater or equals than minimumInterferenceForZero\n");
							}*/
							

						//}
						/* else {
							printf("Skipping PS");
						}*/
					}
					//(*weightedProbability) = (*weightedProbability) + t_p * t_s;
					//(*weightsSum) = (*weightsSum) + t_p;

					//(*weightedProbability) = (*weightedProbability) + tp_aux * t_s;
					//(*weightsSum) = (*weightsSum) + tp_aux;

					weightedProbability += total_aux * t_s;
					weightsSum += total_aux;

					//printf("] P_T=%lf P_S=%lf\n ", total_aux, t_s);
					//getCalculateProbInCombination(topoGraph, graph, single_interference_node_succ_prob, sta_index, nid, ap, noisePlusIntInW, linksParams, i + 1, transmissionControl, interferingNodesNumber, isZeroSuccessProbAux, weightedProbability, weightsSum, minimumInterferenceForZero, tp_aux);
					t_p[top] = total_aux;
					stack[top++] = i;
				}// else {
				//	transmissionControl[i] = transmissionControl[i] * -1;
				//}
				
				//isZeroSuccessProbAux = isZeroSuccessProb;
				//noisePlusIntInW -= interference_sta;
				//interference_sta = 0;
			//}
			i++;
		}
		//i--;
		//if (valid){
		//	j--;
		//}
		i--;
		top--;
		int prev_i = stack[top];
		for (int k = prev_i; k <= i; k++){
		//for (int k = top-1; k <= i; k++){
			int n_aux = transmissionControl[k];
			if (n_aux > 0){
				transmissionControl[k] = transmissionControl[k] * -1;
				noisePlusIntInW -= interference_at_destination_by_interferer[k];
			}
		}
		
		//i = j + 1;
		//j--;
		//i++;
		i = stack[top];
		/*int n_aux = transmissionControl[i];
		if (n_aux > 0){
			transmissionControl[i] = transmissionControl[i] * -1;
			noisePlusIntInW -= interference_at_destination_by_interferer[i];
		}*/
		i++;
	}

	//double final_p = (*weightedProbability)/(*weightsSum);
	double final_p = (weightedProbability)/(weightsSum);
	//printf("%lf", final_p);
	memset(graph->nodeTransProb, 0, sizeof(double) * graph->numberOfNodes);

	free(transmissionControl);
	free(single_interference_node_succ_prob);
	free(interference_at_destination_by_interferer);
	free(stack);
	free(t_p);
	//free(weightedProbability);
	//free(weightsSum);
	//free(minimumInterferenceForZero);

	//return calculateAccProb(graph, final_p, sta_index);

	return final_p;
}

double calculateProb(t_graph * topoGraph, t_sgraph * graph, int sta_index, t_link_params *** linksParams){
	double p;
	if(graph->downlink) { //If downlink, calculate both way probability
		double origin_dest_prob = calculateProbability(topoGraph, graph, sta_index, linksParams, graph->downlink, 0);
		//double ack_prob = calculateProbability(topoGraph, graph, sta_index, linksParams, (!graph->downlink), 1);
		//p = origin_dest_prob * ack_prob;
		//printf("%d FLOW_P=%lf, ACK_P=%lf, MULT=%lf\n", sta_index, origin_dest_prob, ack_prob, origin_dest_prob * ack_prob);
		p = origin_dest_prob;
	} else {
		double sta_ap_prob = calculateProbability(topoGraph, graph, sta_index, linksParams, 0, 0);
		p = sta_ap_prob;
	}
	double acc = calculateAccProb(graph, p, sta_index);
	//printf("Probability for %d is: %lf\n", sta_index, p);
	//printf("Acc. Probability for %d is: %lf\n", sta_index, acc);
	return acc;
}

/*double calculateProbabilityRecursive(t_graph * topoGraph, t_sgraph * graph, int sta_index, t_link_params *** linksParams){
	//return 1;
	//int staId = (long) arrayGet(graph->staArray, sta_index);

	int nid = (long) arrayGet(graph->staArray, sta_index);
	int ap = graph->associationVector[sta_index];

	double success_prob_without_interference = calculateSuccessProbabilityNoInterference(topoGraph, graph, nid, ap, 0);
	//printf("SuccProbNoInterference=%f\n", success_prob_without_interference);


	int interferingNodesNumber = listLength(graph->interferingNodes[sta_index]);
	if (interferingNodesNumber == 0){
		//printf("Probability for %d=%f\n", staId, success_prob_without_interference);
		return success_prob_without_interference;
	}

	if (success_prob_without_interference < 0.01){
		//printf("IS ZERO!\n");
		//printf("Probability for %d=%f\n", staId, 0.0);
		return 0;
	}



	//printf("[]"); 
	//printf("> PS(%d) [%f]\n", staId, success_prob_without_interference);

	//printf("Calculate Probability of node %d\n", staId);
	//printf("Node %d has %d interfering nodes\n", staId, interferingNodesNumber);

	int * transmissionControl;
	MALLOC(transmissionControl, interferingNodesNumber * sizeof(double));

	double * single_interference_node_succ_prob;
	MALLOC(single_interference_node_succ_prob, graph->numberOfNodes * sizeof(double));
	memset(single_interference_node_succ_prob, 0, sizeof(double) * graph->numberOfNodes);

	//int debug = 0;

	//if(sta_index == 27){
	//	debug = 1;
	//}
	



	double noiseInW = dbmToW(NOISE);

	int counter_of_interferers_that_lead_to_zero_succ_prob = 0;
	//arraySet(transmissionControl, 0, (void *) (long) staId + 1);
	int idx = 0;
	//printf("Interfering with %d:[", nid);
	for (int interferingNodeIdPlusOne = (long) listBegin(graph->interferingNodes[sta_index]); interferingNodeIdPlusOne; interferingNodeIdPlusOne = (long) listNext(graph->interferingNodes[sta_index])) {
		int interferingNodeId = interferingNodeIdPlusOne - 1;
		double single_interferer_prob_s = calculateSuccessProbabilityGivenSingleInterferer(topoGraph, graph, nid, ap, noiseInW, interferingNodeId);

		single_interference_node_succ_prob[interferingNodeId] = single_interferer_prob_s;
		if(single_interferer_prob_s == 0){
			counter_of_interferers_that_lead_to_zero_succ_prob++;
		} 

		//printf("%d, ", interferingNodeId);
		//arraySet(transmissionControl, idx, (void *) (long) ((interferingNodeIdPlusOne)));
		transmissionControl[idx] = interferingNodeIdPlusOne * -1;
		//arraySet(transmissionControl2, idx - 1, (void *) (long) ((interferingNodeIdPlusOne - 1)));
		idx += 1;
	}
	//printf("]\n");
	//int i = interferingNodesNumber - 1;

	if(counter_of_interferers_that_lead_to_zero_succ_prob == interferingNodesNumber){
		//exit(1);
		//printf("All leads to zero prob\n");
		return 0;
	}

	//return 1;
	//printf("Marked: [");
	//for (int i = 0 ; i < arrayLength(marked_clusters);i++){
	//	printf("%ld, ", (long) arrayGet(marked_clusters, i));
	//}
	//printf("]\n");

	//t_array * state = arrayNew(graph->numberOfNodes);
	//arrayClear(state);



	double * weightedProbability;
	double * weightsSum;
	MALLOC(weightedProbability, sizeof(double));
	* weightedProbability = 0;
	MALLOC(weightsSum, sizeof(double));
	* weightsSum = 0;

	double * minimumInterferenceForZero;
	MALLOC(minimumInterferenceForZero, sizeof(double));
	* minimumInterferenceForZero = 100000;
	
	getCalculateProbInCombination(topoGraph, graph, single_interference_node_succ_prob, sta_index, nid, ap, noiseInW, linksParams, 0, transmissionControl, interferingNodesNumber, 0, weightedProbability, weightsSum, minimumInterferenceForZero, 1);

	double final_p = (*weightedProbability)/(*weightsSum);

	memset(graph->nodeTransProb, 0, sizeof(double) * graph->numberOfNodes);

	free(transmissionControl);
	free(single_interference_node_succ_prob);
	free(weightedProbability);
	free(weightsSum);
	free(minimumInterferenceForZero);

	return final_p;
}*/

/*double calculateProbability2(t_graph * topoGraph, t_sgraph * graph, int sta_index, t_link_params *** linksParams){

	int nid = (long) arrayGet(graph->staArray, sta_index);
	int ap = graph->associationVector[sta_index];


	//int staId = (long) arrayGet(graph->staArray, sta_index);
	double success_prob_without_interference = calculateSuccessProbabilityNoInterference(topoGraph, graph, nid, ap, 0);
	//printf("SuccProbNoInterference=%f\n", success_prob_without_interference);


	int interferingNodesNumber = listLength(graph->interferingNodes[sta_index]);
	if (interferingNodesNumber == 0){
		//printf("Probability for %d=%f\n", staId, success_prob_without_interference);
		return success_prob_without_interference;
	}

	if (success_prob_without_interference < 0.01){
		//printf("IS ZERO!\n");
		//printf("Probability for %d=%f\n", staId, 0.0);
		return 0;
	}

	//printf("[]"); 
	//printf("> PS(%d) [%f]\n", staId, success_prob_without_interference);

	//printf("Calculate Probability of node %d\n", staId);
	//printf("Node %d has %d interfering nodes\n", staId, interferingNodesNumber);
	
	//t_array * transmissionControl = arrayNew(interferingNodesNumber + 1);
	//t_array * transmissionControl = arrayNew(interferingNodesNumber);
	//t_array * transmissionControl2 = arrayNew(interferingNodesNumber);

	int * transmissionControl;
	MALLOC(transmissionControl, interferingNodesNumber * sizeof(double));

	double * single_interference_node_succ_prob;

	MALLOC(single_interference_node_succ_prob, graph->numberOfNodes * sizeof(double));
	memset(single_interference_node_succ_prob, 0, sizeof(double) * graph->numberOfNodes);

	//int debug = 0;

	//if(sta_index == 27){
	//	debug = 1;
	//}


	double noiseInW = dbmToW(NOISE);

	int counter_of_interferers_that_lead_to_zero_succ_prob = 0;
	//arraySet(transmissionControl, 0, (void *) (long) staId + 1);
	int idx = 0;
	//printf("Interfering with %d:[", nid);
	for (int interferingNodeIdPlusOne = (long) listBegin(graph->interferingNodes[sta_index]); interferingNodeIdPlusOne; interferingNodeIdPlusOne = (long) listNext(graph->interferingNodes[sta_index])) {
		int interferingNodeId = interferingNodeIdPlusOne - 1;
		double single_interferer_prob_s = calculateSuccessProbabilityGivenSingleInterferer(topoGraph, graph, nid, ap, noiseInW, interferingNodeId);

		single_interference_node_succ_prob[interferingNodeId] = single_interferer_prob_s;
		if(single_interferer_prob_s == 0){
			counter_of_interferers_that_lead_to_zero_succ_prob++;
		} 

		//printf("%d, ", interferingNodeId);
		//arraySet(transmissionControl, idx, (void *) (long) ((interferingNodeIdPlusOne)));
		transmissionControl[idx] = interferingNodeIdPlusOne;
		//arraySet(transmissionControl2, idx - 1, (void *) (long) ((interferingNodeIdPlusOne - 1)));
		idx += 1;
	}
	//printf("]\n");
	//int i = interferingNodesNumber - 1;

	if(counter_of_interferers_that_lead_to_zero_succ_prob == interferingNodesNumber){
		//exit(1);
		return 0;
	}

	//printf("Marked: [");
	//for (int i = 0 ; i < arrayLength(marked_clusters);i++){
	//	printf("%ld, ", (long) arrayGet(marked_clusters, i));
	//}
	//printf("]\n");

	//t_array * state = arrayNew(graph->numberOfNodes);
	//arrayClear(state);



	double weightedProbability = 0;
	double weightsSum = 0;
  
    //Run from counter 111..1 to 000..0
	//while (counter > 0){
	//	counter--;
	//}
	//
	if(0){
		long long int pow_set_size = pow(2, interferingNodesNumber); 
    	long long int counter, j, k;
		int n1, n2; 

		int counter2 = 0;
		if(debug) printf("Power set size: %lld\n", pow_set_size);

		//printf("Counter-based Generated Possibilitities:\n");
		counter = (pow_set_size - 1);
		t_list * transmitting;
		while(counter > 0){
			transmitting = listNew();
			int will_have_zero_succ_prob = 0;
		//for(counter = (pow_set_size - 1); counter > 0; counter--) {
			//printf("Counter: %d\n", counter); 
			//if (counter > 20000) exit(0);
			if(debug) printf("["); 
			for(j = interferingNodesNumber-1; j >= 0 ; j--) { 
			// Check if jth bit in the counter is set 
			//	If set then print jth element from set 
				//if(debug) printf("Access %d\n", interferingNodesNumber-j-1);
				n1 = (long) arrayGet(transmissionControl2, interferingNodesNumber-j-1);
				if(counter & (1<<j)){
					if(debug) printf("Bit %lld is set\n",j);
					//for (int k = j+1; k < interferingNodesNumber; k++){
					for (k = j-1; k >= 0 ; k--){
						if(counter & (1<<k)){
							//if(debug) printf("Bit %d (k) is set\n",k);
							//if(debug) printf("Access k %d\n", interferingNodesNumber-k-1);
							n2 = (long) arrayGet(transmissionControl2, interferingNodesNumber-k-1);
							if(debug) printf("Are %d and %d neighbors?", n1, n2);
							if(isNeighborsById(graph, n1, n2)){
								counter = counter - pow(2, k);
								if(debug) printf("Counter changed to %lld k is %lld\n", counter, k);
							}
						}
					}
					//arraySet(transmissionControl, interferingNodesNumber-j, (void *) (long) ((abs((long) arrayGet(transmissionControl, interferingNodesNumber-j)))));
					//int id = (long) arrayGet(transmissionControl, interferingNodesNumber-j);
					//printf("%d, ",abs(id)-1);
					if(debug) printf("%d, ", n1);
					listAdd(transmitting, (void *) (long) (n1 + 1));
					if(single_interference_node_succ_prob[n1] == 0){
						will_have_zero_succ_prob = 1;
					}
					//printf("%c", set[j]);
				} 
				//else {
				//	arraySet(transmissionControl, interferingNodesNumber-j, (void *) (long) ((abs((long) arrayGet(transmissionControl, interferingNodesNumber-j))) * -1));
				//}
			}
			if(debug) printf("] ");


			double t_p = calculateTransmissionProbability3(graph, sta_index, transmitting, linksParams);
			//double t_p = calculateTransmissionProbability2(graph, sta_index, transmissionControl, linksParams);
			//if (t_p > 0){
			//clock_t begin = clock();
			double t_s = 0;
			//printf("pzc:%d c:%d pzc&c:%d", prob_zero_comb, counter, (prob_zero_comb & counter));

			if (will_have_zero_succ_prob == 1){
				t_s = 0;
				//printf("Is zero!!!!!");
				//exit(0);
			} else {
				if(listLength(transmitting) == 1){
					t_s = single_interference_node_succ_prob[((long) listBegin(transmitting)) - 1];
				} else {
					t_s = calculateSuccessProbability3(topoGraph, graph, sta_index, transmitting);
				}
			}

			if(debug) printf("> PS(%d) [%f]\n", staId, t_s);
			//if (counter2>5){
			//	exit(0);
			//}
			//counter2++;
			
			//printf("P_S: took %f\n", (double)(clock() - begin) / CLOCKS_PER_SEC);
			//printf("> PS(%d) [%f]\n", staId, t_s);
			//printf("> Pweighted [%f] + PT(Interfering) [%f] * PS(%d) [%f] = %f\n", weightedProbability, t_p, staId, t_s, t_p * t_s);
			weightedProbability += t_p * t_s;
			weightsSum += t_p;
			
			counter--;
			listFree(transmitting);
			free(transmitting);
		} 

		//exit(0);

	//#################ORIGINAL##################
	} else {
		//int counter = 0;
		//int end_of_combinations = 0;
		int interfering_enabled_counter = interferingNodesNumber;

		//int z = -1;
		//int z_position_enabled = 1;
		int will_have_zero_succ_prob, sta_id_of_enabled = 0;
		//t_list * transmitting;

		while (interfering_enabled_counter > 0){
			//transmitting = listNew();
			will_have_zero_succ_prob = 0;
			sta_id_of_enabled = 0;
			//printf("Calculating Combination Probability: [");
			//for (int z = 0 ; z < interferingNodesNumber + 1; z++){
			//	int id = (long) arrayGet(transmissionControl, z);
			//	if (id > 0){
			//		printf("%d, ",abs(id)-1);
			//		arraySet(state, abs(id)-1, (void *) (long) 1);
			//	} else {
			//		printf("-%d, ",(abs(id)-1));
			//		arraySet(state, abs(id)-1, (void *) (long) -1);
			//	}
			//}
			printf("]\n");
			//if(debug) printf("[");
			//We now need to check if the combination is valid
			
			//int last_disabled_neighbor = 0;
			for (int j = 0; j < interferingNodesNumber; j++){
				//int n_aux = (long) arrayGet(transmissionControl, j);
				int n_aux = transmissionControl[j];
				//printf("N1=%d\n", abs(n1)-1);
				if (n_aux > 0){
					int n1 = abs(n_aux)-1;
					//if(z > 0 || (j >= z && z_position_enabled)){
						//z = -1;
						for (int k = j+1; k < interferingNodesNumber; k++){
							//printf("N2=%d\n", abs(n2)-1);
							//printf("Are %d and %d neighbors?", n1, n2);
							//n_aux = (long) arrayGet(transmissionControl, k);
							n_aux = transmissionControl[k];
							if (n_aux > 0){
								int n2 = abs(n_aux)-1;
								if(isNeighborsById(graph, n1, n2)){
									//Combination is not valid, we can skip subsequent combinations that have this same conflict
									//printf("Combination not valid: [");
									//for (int z = 0 ; z < interferingNodesNumber + 1; z++){
									//	int id = (long) arrayGet(transmissionControl, z);
									//	if (id > 0){
									//		printf("%d, ",abs(id)-1);
									//		arraySet(state, abs(id)-1, (void *) (long) 1);
									//	} else {
									//		printf("-%d, ",(abs(id)-1));
									//		arraySet(state, abs(id)-1, (void *) (long) -1);
									//	}
									//}
									//printf("] %d and %d are neighbors and are enabled\n", abs(n1)-1, abs(n2)-1);
									//printf("%d and %d are neighbors and are enabled\n", n1, n2);
									//arraySet(transmissionControl, k, (void *) (long) (((long) arrayGet(transmissionControl, k)) * -1));
									transmissionControl[k] = n_aux * -1;
									interfering_enabled_counter--;
									//last_disabled_neighbor = k;
								}
							}
						}
					//} 
					//else {
					//	printf("Skipping verification\n");
					//}
					//listAdd(transmitting, (void *) (long) (n1 + 1));
					//if(debug) printf("%d, ", n1);
					if(single_interference_node_succ_prob[n1] == 0){
						will_have_zero_succ_prob = 1;
					}
					if(interfering_enabled_counter == 1){
						sta_id_of_enabled = n1;
					}
				}
			}

			//z = last_disabled_neighbor;
			//if(debug) printf("]\n");

			//if(debug) {
			//	printf("Calculating Combination Probability: [");
			//	for (int z = 0 ; z < interferingNodesNumber; z++){
			//		//int id = (long) arrayGet(transmissionControl, z);
			//		int id = transmissionControl[z];
			//		if (id > 0){
			//			printf("%d, ",abs(id)-1);
			//			//arraySet(state, abs(id)-1, (void *) (long) 1);
			//		} else {
			//			printf("-%d, ",(abs(id)-1));
			//			//arraySet(state, abs(id)-1, (void *) (long) -1);
			//		}
			//	}
			//	//printf("]\n");
			//}

			//float t_p = calculateTransmissionProbability(graph, sta_index, state, linksParams);
			//printf("t_p %d = %f\n", staId, t_p);
			//if (t_p > 0){
			//	float t_s = calculateSuccessProbability(topoGraph, graph, sta_index, state);

			//clock_t begin = clock();
			
			
			//printf("P_T: took %f\n", (double)(clock() - begin) / CLOCKS_PER_SEC);
			//float t_p2 = calculateTransmissionProbability(graph, sta_index, state, linksParams);
			//printf("%d t_p = %f, t_p2 = %f\n", staId, t_p, t_p2);

			
			//double t_p = calculateTransmissionProbability2(graph, sta_index, transmissionControl, linksParams);

			double t_p = calculateTransmissionProbability4(graph, sta_index, transmissionControl, interferingNodesNumber, linksParams);

			//double t_p = calculateTransmissionProbability3(graph, sta_index, transmitting, linksParams);
			//if (t_p > 0){
			//clock_t begin = clock();


			double t_s = 0;
			if (!(will_have_zero_succ_prob == 1)) {
				if(interfering_enabled_counter == 1){
					t_s = single_interference_node_succ_prob[sta_id_of_enabled];
				} else {
					//t_s = calculateSuccessProbability2(topoGraph, graph, sta_index, transmissionControl);
					t_s = calculateSuccessProbability4(topoGraph, graph, nid, ap, noiseInW, transmissionControl, interferingNodesNumber);
					//t_s = calculateSuccessProbability3(topoGraph, graph, nid, ap, transmitting);
				}
			}

			//printf("] P_T=%lf P_S=%lf\n", t_p, t_s);

			//double t_s = calculateSuccessProbability2(topoGraph, graph, sta_index, transmissionControl);
			//printf("P_S: took %f\n", (double)(clock() - begin) / CLOCKS_PER_SEC);
			//if(debug) printf("> PS(%d) [%f]\n", staId, t_s);
			//printf("> Pweighted [%f] + PT(Interfering) [%f] * PS(%d) [%f] = %f\n", weightedProbability, t_p, staId, t_s, t_p * t_s);
			
			weightedProbability += t_p * t_s;
			weightsSum += t_p;
			//}

			//printf("Decreasing\n");
			//int settled = 0;
			int x = interferingNodesNumber - 1;

			//printf("Interfering Number: %d\n", interferingNodesNumber);
			//printf("Interfering Enabled Counter: %d\n", interfering_enabled_counter);
			int n_aux;
			//while (interfering_enabled_counter != 0 && x >= 0 && settled == 0){
			while (interfering_enabled_counter != 0 && x >= 0){
				//printf("Checking %d\n", abs((long) arrayGet(transmissionControl, x))-1);
				//n_aux = (long) arrayGet(transmissionControl, x);
				n_aux = transmissionControl[x];
				if (n_aux > 0){ //If enabled, disable
					//printf("Disabling %d\n", abs((long) arrayGet(transmissionControl, x))-1);
					//arraySet(transmissionControl, x, (void *) (long) ((n_aux) * -1));
					transmissionControl[x] = n_aux * -1;
					interfering_enabled_counter--;
					//settled = 1;
					break;
				} else { //If disabled, enable
					//arraySet(transmissionControl, x, (void *) (long) ((n_aux) * -1));
					transmissionControl[x] = n_aux * -1;
					//if(x == z) z_position_enabled = 1;
					interfering_enabled_counter++;
					x--;
				}
			}

			//listFree(transmitting);
			//free(transmitting);

			//exit(0);
			//printf("x=%d\n",x);
			//if (counter>5){
			//	exit(0);
			//}
			//counter++;
		}
	//}

	//double final_p;
	//if (weightedProbability == 0){
	//	final_p = (double) 0;
	//} else {
	//	final_p = (weightedProbability/weightsSum);
	//}
	double final_p = (weightedProbability/weightsSum);

	memset(graph->nodeTransProb, 0, sizeof(double) * graph->numberOfNodes);
	//reset_p_trans_k_memoization(graph, staId);

	//arrayFree(state);
	//arrayFree(transmissionControl);
	free(transmissionControl);
	//free(state);
	//printf("Probability for %d=%f\n", staId, final_p);

	free(single_interference_node_succ_prob);
	return final_p;
}*/



double getNodeAvgProbability(t_graph * topoGraph, t_sgraph * graph, int node_index, t_link_params *** linksParams){
	if (graph->nodeAvgSuccessProb[node_index] < 0){
		//graph->nodeAvgSuccessProb[node_index] = calculateProbability(topoGraph, graph, node_index, linksParams);
		//double p = calculateProbability(topoGraph, graph, node_index, linksParams);
		calculateProb(topoGraph, graph, node_index, linksParams);
		//printf("P(%d)=%lf\n", node_index, p);
		//printf("P(%d)=%lf\n", node_index, graph->nodeAvgSuccessProb[node_index]);
	}
	return graph->nodeAvgSuccessProb[node_index];
}

void sGraphAddAllFromCombination(t_array * combination, t_graph * topoGraph, t_sgraph * graph){
	for (int i = 0; i < arrayLength(combination); i++){
		int sta = (long) arrayGet(arrayGet(combination, i), 0);
		int ap = (long) arrayGet(arrayGet(combination, i), 1);
		int ch = (long) arrayGet(arrayGet(combination, i), 2);
		graph->associationVector[sta] = ap;
		graph->staNumPerAP[ap] += 1;
		graph->channelVector[sta] = ch;
		graph->channelVector[ap] = ch;
	}

	//if(graph->downlink){
		for (int i = 0; i < arrayLength(graph->apArray); i++){
			checkConflictingLinks(topoGraph, graph, (long) arrayGet(arrayGet(graph->apArray, i), 0)); //Check Conflicts
		}
	//} else {
		for (int i = 0; i < arrayLength(combination); i++){
			checkConflictingLinks(topoGraph, graph, i); //Check Conflicts
		}
	//}
}

void updateAllAirTimesAndProbabilities(t_graph * topoGraph, t_sgraph * graph, t_link_params *** linksParams){
	//TODO: Airtime does not depend on the destination! Separe linksParams info.
	for (int i = 0; i < graph->numberOfNodes; i++){
		if(isAP(graph, i)){
			double airtimesSum = 0;
			if (graph->staNumPerAP[i] == 0){
				for (int neighbor = (long) listBegin(graph->neighborhood[i]); neighbor; neighbor = (long) listNext(graph->neighborhood[i])) {
					int neighborIndex = neighbor - 1;
					sGraphDelNeighbor(graph, neighborIndex, i);
				}
				for (int neighbor = (long) listBegin(graph->interferingNodes[i]); neighbor; neighbor = (long) listNext(graph->interferingNodes[i])) {
					int interfererIndex = neighbor - 1;
					sGraphDelInterfering(graph, interfererIndex, i);
				}
				continue;
			}

			for (int neighbor = (long) listBegin(graph->neighborhood[i]); neighbor; neighbor = (long) listNext(graph->neighborhood[i])) {
				int neighborIndex = neighbor - 1;
				airtimesSum += linksParams[neighborIndex][0]->airtime;
				//printf("%d is neighbor of %d\n", neighborIndex, i);
			}
			//printf("%d\n",i);
			graph->airtimeSum[i] = airtimesSum + linksParams[i][0]->airtime;
			//printf("ATS %d=%lf\n",i, graph->airtimeSum[i]);
		} else {
			double airtimesSum = 0;
			for (int neighbor = (long) listBegin(graph->neighborhood[i]); neighbor; neighbor = (long) listNext(graph->neighborhood[i])) {
				int neighborIndex = neighbor - 1;
				airtimesSum += linksParams[(long) arrayGet(graph->staArray,neighborIndex)][graph->associationVector[neighborIndex]]->airtime;
			}
			//printf("%d\n",i);
			graph->airtimeSum[i] = airtimesSum + linksParams[i][graph->associationVector[i]]->airtime;
		}
	}
	for (int i = 0; i < arrayLength(graph->staArray); i++){ //This should be the probability of an STA to receive a packet
		//graph->nodeAvgSuccessProb[i] = calculateProbability(topoGraph, graph, i, linksParams);
		calculateProb(topoGraph, graph, i, linksParams);
	}
}



void sGraphChangeAssociation(t_graph * topoGraph, t_sgraph * graph, int sta_index, int ap, int channel, t_link_params *** linksParams){
	int staId = (long) arrayGet(graph->staArray, sta_index);
	int previously_associated = graph->associationVector[sta_index];
	int previous_channel = graph->channelVector[sta_index];

	//printf("Changing %d association %d CH%d -> %d CH%d\n",staId, previously_associated, previous_channel, ap, channel);

	if (graph->downlink){
		memset(graph->changed_neighborhood_nodes, 0, sizeof(int) * graph->numberOfNodes);
		graph->associationVector[sta_index] = ap; //Update STA association information
		graph->changed_neighborhood_nodes[ap] = 1;
		graph->channelVector[sta_index] = channel;
		if (previously_associated != ap){
			if (previously_associated >= 0){
				graph->staNumPerAP[previously_associated] -= 1;
				//Requires recalculation of probability in each of theses nodes, should recalculate for each STA connected to an AP.
				if (graph->staNumPerAP[previously_associated] == 0){ //No STAs in this AP anymore, remove AP from neighbors and interferers
					for (int neighbor = (long) listBegin(graph->neighborhood[previously_associated]); neighbor; neighbor = (long) listNext(graph->neighborhood[previously_associated])) {
						int neighborIndex = neighbor - 1;
						sGraphDelNeighbor(graph, neighborIndex, previously_associated);
						graph->changed_neighborhood_nodes[neighborIndex] = 1;
					}
					for (int neighbor = (long) listBegin(graph->interferingNodes[previously_associated]); neighbor; neighbor = (long) listNext(graph->interferingNodes[previously_associated])) {
						int interfererIndex = neighbor - 1;
						sGraphDelInterfering(graph, interfererIndex, previously_associated);
						graph->changed_neighborhood_nodes[interfererIndex] = 1;
					}
				}
			}
			graph->staNumPerAP[ap] += 1;
			if (graph->staNumPerAP[ap] == 1){ //This AP now has an STA associated to it, and it may interfere with others.
				checkConflictingLinks(topoGraph, graph, ap); //Check Conflicts
				for (int neighbor = (long) listBegin(graph->neighborhood[ap]); neighbor; neighbor = (long) listNext(graph->neighborhood[ap])) {
					int neighborIndex = neighbor - 1;
					graph->changed_neighborhood_nodes[neighborIndex] = 1;
				}
				for (int neighbor = (long) listBegin(graph->interferingNodes[ap]); neighbor; neighbor = (long) listNext(graph->interferingNodes[ap])) {
					int interfererIndex = neighbor - 1;
					graph->changed_neighborhood_nodes[interfererIndex] = 1;
				}
			}

			for (int i=0; i < graph->numberOfNodes; i++){
				if(!isAP(graph, i)){
					int associated_ap = graph->associationVector[i];
					if (associated_ap != -1){
						if (graph->changed_neighborhood_nodes[associated_ap] == 1){
							//printf("Calculating prob for STA %d at AP %d\n", i, associated_ap);
							calculateProb(topoGraph, graph, i, linksParams);
						}
					}
				}
			}
		}
		return;
	}
	
	if (previously_associated >= 0 && previous_channel == channel){

		//printf("Potentially skippable?\n");
		graph->associationVector[sta_index] = ap;
		//graph->channelVector[sta_index] = channel;
		//graph->nodeAvgSuccessProb[sta_index] = calculateProbability(topoGraph, graph, sta_index, linksParams);
		calculateProb(topoGraph, graph, sta_index, linksParams);
		//printf("Same channel skip\n");
		return;
	}

	t_list * modifiedIndexes = listNew();

	memset(graph->changed_neighborhood_nodes, 0, sizeof(int) * graph->numberOfNodes);
	if(previously_associated >= 0){
		double previous_airtime = linksParams[staId][previously_associated]->airtime;

		//Update previous neighbors airtime
		//printf("Old neighbors: [");
		for (int neighbor = (long) listBegin(graph->neighborhood[sta_index]); neighbor; neighbor = (long) listNext(graph->neighborhood[sta_index])) {
			int neighborIndex = neighbor - 1;
			//printf("Neighbor DEL %d\n", arrayGet(graph->staArray,neighborIndex));
			graph->airtimeSum[neighborIndex] = graph->airtimeSum[neighborIndex] - previous_airtime;

			sGraphDelNeighbor(graph, staId, (long) arrayGet(graph->staArray, neighborIndex));
			/*listDel(graph->neighborhood[neighborIndex], (void *) (long) (sta_index + 1));
			graph->neighborhoodMatrix[staId][(long) arrayGet(graph->staArray, neighborIndex)] = 0;
			graph->neighborhoodMatrix[(long) arrayGet(graph->staArray, neighborIndex)][staId] = 0;*/

			graph->changed_neighborhood_nodes[neighborIndex] = 1;

			//printf("%ld, ", (long) arrayGet(graph->staArray, neighborIndex));

			//graph->nodeTransProb[neighborIndex] = -1;
			//graph->nodeAvgSuccessProb[neighborIndex] = -1;
			//listAdd(modifiedIndexes, (void *) (long) (neighborIndex + 1));
			//graph->nodeAvgSuccessProb[neighborIndex] = calculateProbability(topoGraph, graph, neighborIndex, linksParams);
		}
		//printf("] ");

		for (int neighbor = (long) listBegin(graph->interferingNodes[sta_index]); neighbor; neighbor = (long) listNext(graph->interferingNodes[sta_index])) {
			int neighborIndex = neighbor - 1;
			//listDel(graph->interferingNodes[neighborIndex], (void *) (long) (sta_index + 1));
			sGraphDelInterfering(graph, neighborIndex, sta_index);
			graph->changed_neighborhood_nodes[neighborIndex] = 1;
			listAdd(modifiedIndexes, (void *) (long) (neighborIndex + 1));
		}

		//listFree(graph->neighborhood[sta_index]); // Access with STA Index + 1 since Stas are stored with Index + 1 in neighbor list
		//free(graph->neighborhood[sta_index]);
		//graph->neighborhood[sta_index] = listNew();
		//listFree(graph->interferingNodes[sta_index]);
		//free(graph->interferingNodes[sta_index]);
		//graph->interferingNodes[sta_index] = listNew();
	}
	graph->associationVector[sta_index] = ap;
	graph->channelVector[sta_index] = channel;

	checkConflictingLinks(topoGraph, graph, sta_index); //Check Conflicts

	double new_airtime = linksParams[staId][ap]->airtime;
	double airtimesSum = 0;

	//printf("New neighbors: [");
	//Update new neighbors airtime
	for (int neighbor = (long) listBegin(graph->neighborhood[sta_index]); neighbor; neighbor = (long) listNext(graph->neighborhood[sta_index])) {
		
		//int aux = (int) neighbor;
		int neighborIndex = neighbor - 1;
		//printf("Neighbor SUM %d\n", arrayGet(graph->staArray,neighborIndex));
		graph->airtimeSum[neighborIndex] = graph->airtimeSum[neighborIndex] + new_airtime; 	//Add airtime to new neighbors.
		//printf("Neighbor airtime sum %f\n", graph->airtimeSum[neighborIndex]);
		//graph->neighborhoodMatrix[staId][(long) arrayGet(graph->staArray, neighborIndex)] = 1;
		//graph->neighborhoodMatrix[(long) arrayGet(graph->staArray, neighborIndex)][staId] = 1;


		//printf("%ld, ", (long) arrayGet(graph->staArray, neighborIndex));

		airtimesSum += linksParams[(long) arrayGet(graph->staArray,neighborIndex)][graph->associationVector[neighborIndex]]->airtime;

		if(graph->changed_neighborhood_nodes[neighborIndex] == 1){
			graph->changed_neighborhood_nodes[neighborIndex] = 0;
		} else {
			//listAdd(modifiedIndexes, (void *) (long) (neighborIndex + 1));
			graph->changed_neighborhood_nodes[neighborIndex] = 1;
		}
	}
	//printf("]\n");

	graph->airtimeSum[sta_index] = airtimesSum + linksParams[staId][ap]->airtime;
	//printf("AS[%d]: %lf\n",sta_index, graph->airtimeSum[sta_index]);

	for (int neighbor = (long) listBegin(graph->interferingNodes[sta_index]); neighbor; neighbor = (long) listNext(graph->interferingNodes[sta_index])) {
		int neighborIndex = neighbor - 1;
		if(graph->changed_neighborhood_nodes[neighborIndex] == 1){
			graph->changed_neighborhood_nodes[neighborIndex] = 0;
		} else {
			listAdd(modifiedIndexes, (void *) (long) (neighborIndex + 1));
			graph->changed_neighborhood_nodes[neighborIndex] = 1;
		}
	}

	//printf("Assoc. %d -> %d, ATS: %f\n", staId, ap, graph->airtimeSum[sta_index]);

	for (int midx = (long) listBegin(modifiedIndexes); midx; midx = (long) listNext(modifiedIndexes)) {
		int modifiedIndex = midx - 1;

		if (graph->changed_neighborhood_nodes[modifiedIndex] == 1){
			//graph->nodeAvgSuccessProb[modifiedIndex] = calculateProbability(topoGraph, graph, modifiedIndex, linksParams);
			calculateProb(topoGraph, graph, modifiedIndex, linksParams);
			graph->changed_neighborhood_nodes[modifiedIndex] = 0;
		}
	}

	calculateProb(topoGraph, graph, sta_index, linksParams);
	//graph->nodeAvgSuccessProb[sta_index] = calculateProbability(topoGraph, graph, sta_index, linksParams);

	listFree(modifiedIndexes);
	free(modifiedIndexes);
}

double getExpBackoffTimeGivenAttempts(int trans_attempts, double slot_time_in_us, int neighborNumber){
	int CW_min = 15;
	double CW_max = 1023;
	double exp_boff = 0;
	//printf("Attempts=%d\n",trans_attempts);
	int retries = (trans_attempts - 1);
	if (retries == 0){
		if(neighborNumber == 0){
			return 0.0;
		} else {
			return 7.5;
		}
	}
	for (int i = 1; i <= retries; i++){
		double CW = ((pow(2, (i-1)) * (CW_min + 1)) - 1);
		if (CW > CW_max){
			CW = CW_max;
		}
		exp_boff += CW/2.0;
		//printf("%d-th attempt=%lf\n",i,exp_boff);
	}
	return exp_boff * slot_time_in_us;
}

void getAPStatsGivenAttempts(t_graph * topoGraph, t_sgraph * graph, int ap, t_link_params *** linksParams, int * totalTransAttempts, double * total_ap_time_trans_wo_bo, double * beta_a, double * totalCycleTimeInUs){

	//alpha_total -> total time consumed with all transmittions attempts of x associated STAs
	//b_s -> expected backoff time for a STA s after i_s attempts
	//beta_a -> sum of the expected backoff time (b_s) of each STA s
	//totalCycleTimeInUs (c) = total_ap_time_trans + beta_a
	double ap_airtime = linksParams[ap][0]->airtime * S_GRAPH_MULTIPLIER;
	//int numOfSTAsAssociated = 0;
	//double total_ap_time_trans_wo_bo = 0;
	//double totalCycleTimeInUs = 0;
	int neighborsNumber = listLength(graph->neighborhood[ap]);
	//int totalTransAttempts = 0; 
	//double beta_a = 0;
	for (int i=0; i < graph->numberOfNodes; i++){
		//if(i != sta_index){
			if(!isAP(graph, i)){
				if(graph->associationVector[i] == ap && checkConflict(topoGraph, ap, i, -82)){
				//if(graph->associationVector[i] == ap){
					//numOfSTAsAssociated++;
					getNodeAvgProbability(topoGraph, graph, i, linksParams);
					int t_attempts_sta = graph->nodeTransAttempts[i];
					if (t_attempts_sta < 0){
						printf("t_attempts_sta is below 0\n");
						exit(1);
					}
					* totalTransAttempts += t_attempts_sta;
					double b_s = getExpBackoffTimeGivenAttempts(t_attempts_sta, 9, neighborsNumber);
					//b_s = getExpBackoffTimeGivenAttempts(t_attempts_sta, 9);
					*beta_a += b_s;
					*total_ap_time_trans_wo_bo += ap_airtime * t_attempts_sta;
					*totalCycleTimeInUs += ap_airtime * t_attempts_sta + b_s;
					//printf("AP AT: %lf, ATTEMPTS: %d, BO: %lf\n", ap_airtime, t_attempts, getExpBackoffTimeGivenAttempts(t_attempts, 9));
				}
			}
		//}
	}
}

double getAirtime(double airtime_in_us, int packetSize, int aggregation){
	if(aggregation == 1){
		double MPDU_AIRTIME = airtime_in_us - (DIFS + PHY + SIFS + BLOCK_ACK);
		//Size of the A-MPDU in number of frames
		double phi = (AMPDU_MAX_SIZE/(packetSize/8) < PPDU_MAX_DURATION/ ((double) MPDU_AIRTIME) ? AMPDU_MAX_SIZE/(packetSize/8) : PPDU_MAX_DURATION/((double) MPDU_AIRTIME));
		double multiplier = (1/phi);
		return (multiplier * ((double) DIFS) + multiplier * ((double) PHY) + MPDU_AIRTIME + multiplier * ((double) SIFS) + multiplier * ((double) BLOCK_ACK));
	} else {
		return airtime_in_us;
	}
}

float sGraphGetSTAExpectedThroughputBasedOnInterference(t_graph * topoGraph, t_sgraph * graph, t_array * packetSizes, int sta_index, t_link_params *** linksParams){
	if (graph->airtimeSum[sta_index] >= 0 || graph->associationVector[sta_index] >= 0) {
		//float p = calculateProbability(topoGraph, graph, sta_index, linksParams);
		//double p = getNodeAvgProbability(topoGraph, graph, sta_index, linksParams);
		//double p = calculateProbability(topoGraph, graph, sta_index, linksParams);
		double airtimeSum = 0;
		if(graph->downlink){
			int ap = graph->associationVector[sta_index];
			//airtimeSum = graph->airtimeSum[ap] * S_GRAPH_MULTIPLIER;
		}else{
			airtimeSum = graph->airtimeSum[sta_index] * S_GRAPH_MULTIPLIER;
		}
		//printf("ATS: %lf\n",airtimeSum);
		//double p_accumulated = p;
		double p_accumulated = getNodeAvgProbability(topoGraph, graph, sta_index, linksParams);
		/*int numberOfTransmissions = 1;
		for (numberOfTransmissions = 1; numberOfTransmissions <= MAX_RETRIES; numberOfTransmissions++){
			if (p_accumulated > 0.5){
				break;
			} else {
				p_accumulated = p_accumulated + (1 - p_accumulated) * p;
			}
		}*/

		int packetSize = (long) arrayGet(packetSizes, sta_index);

		if(p_accumulated < 0 || p_accumulated > 1){
			printf("Error: probability of %d out of range [0,1] -> %lf", sta_index, p_accumulated);
			exit(1);
		}

		int numberOfTransmissions = graph->nodeTransAttempts[sta_index];
		//printf("numberOfTransmissions[%d]=%d\n",sta_index, numberOfTransmissions);

		//int staId = (long) arrayGet(graph->staArray,sta_index);
		//int ap = graph->associationVector[sta_index];
		//printf("STA=%d, Prob=%f, Accumulated Prob=%f, ExtraProb=%f\n",sta_index, p, p_accumulated, prob_extra_tput);
		//double airtimeSum = graph->airtimeSum[sta_index] * S_GRAPH_MULTIPLIER;
		float expThroughput = 0;
		/*if(graph->downlink){
			int ap = graph->associationVector[sta_index];
			int numOfSTAsAssociated = 0;
			double totalExpBoffTimeInUs = 0;
			for (int i=0; i < graph->numberOfNodes; i++){
				//if(i != sta_index){
					if(!isAP(graph, i)){
						if(graph->associationVector[i] == ap && checkConflict(topoGraph, ap, i, -82)){
						//if(graph->associationVector[i] == ap){
							numOfSTAsAssociated++;
							getNodeAvgProbability(topoGraph, graph, i, linksParams);
							int t_attempts = graph->nodeTransAttempts[i];
							if (t_attempts < 0){
								printf("t_attempts is below 0\n");
								exit(1);
							}
							totalExpBoffTimeInUs += getExpBackoffTimeGivenAttempts(t_attempts, 9);
						}
					}
				//}
			}
			if (numOfSTAsAssociated == 0){ //Case in which there is only one STA mapped to an AP, but link is so bad that it cannot associate
				numOfSTAsAssociated = 1;
			}
			expThroughput =  (packetSize * p_accumulated) / ((airtimeSum + totalExpBoffTimeInUs) * numberOfTransmissions * numOfSTAsAssociated);
		*/
		if(graph->downlink){
			int ap = graph->associationVector[sta_index];
			double ap_airtime = getAirtime(linksParams[ap][0]->airtime * S_GRAPH_MULTIPLIER, packetSize, graph->aggregation);

			int * totalTransAttempts_a;
			double * alpha_t_a, * beta_a, * c_a;

			MALLOC(totalTransAttempts_a, sizeof(int));
			MALLOC(alpha_t_a, sizeof(double));
			MALLOC(beta_a, sizeof(double));
			MALLOC(c_a, sizeof(double));

			* totalTransAttempts_a = 0;
			* beta_a = 0;
			* alpha_t_a = 0;
			* c_a = 0;

			int * totalTransAttempts_n;
			double * alpha_t_n, * beta_n, * c_n;

			MALLOC(totalTransAttempts_n, sizeof(int));
			MALLOC(alpha_t_n, sizeof(double));
			MALLOC(beta_n, sizeof(double));
			MALLOC(c_n, sizeof(double));

			getAPStatsGivenAttempts(topoGraph, graph, ap, linksParams, totalTransAttempts_a, alpha_t_a, beta_a, c_a);

			//printf("beta_%d=%lf\n",ap, *beta_a);

			double tau_a = 0;
			double c_n_sum = 0;
			double prod_prob = 1;
			for (int neighbor = (long) listBegin(graph->neighborhood[ap]); neighbor; neighbor = (long) listNext(graph->neighborhood[ap])) {
				int neighborIndex = neighbor - 1;

				* totalTransAttempts_n = 0;
				* beta_n = 0;
				* alpha_t_n = 0;
				* c_n = 0;
				
				getAPStatsGivenAttempts(topoGraph, graph, neighborIndex, linksParams, totalTransAttempts_n, alpha_t_n, beta_n, c_n);
				//tau_a += * alpha_t_n;
				//c_n_sum += * c_n;
				if (* totalTransAttempts_n > 0){
					
					airtimeSum += getAirtime((linksParams[neighborIndex][0]->airtime) * S_GRAPH_MULTIPLIER, packetSize, graph->aggregation);

					if (* beta_n == 0){
						prod_prob *= 0;
					} else {
						prod_prob *= (* beta_n / * c_n);
					}
					//printf("prod_prob_N_%d=%lf\n",neighborIndex, (* beta_n / * c_n));
				}

			}

			/*if (prod_prob < 0.1){
				prod_prob = 0.1;
			}*/

			//double z_a = (* beta_a / c_n_sum) * tau_a;


			//printf("prod_prob_total_neighbors_of_%d=%lf\n",ap,prod_prob);
			//printf("total_trans_attempt_%d=%d\n", ap, * totalTransAttempts_a);

			if(!checkConflict(topoGraph, sta_index, ap, -82)){
				expThroughput = 0;
				//printf("STA %d is zero, because it couldn't associate\n", sta_index);
			} else {
				//expThroughput =  (packetSize * p_accumulated) / (* c_a + z_a);
				//expThroughput =  (packetSize * p_accumulated) / (* alpha_t_a + (* beta_a/prod_prob));
				/*if (* beta_a == 0){
					expThroughput =  (packetSize * p_accumulated) / (* alpha_t_a );
				} else {
					expThroughput =  (packetSize * p_accumulated) / (* alpha_t_a + (* beta_a/prod_prob));
				}*/

				/*if (* beta_a == 0){
					expThroughput =  (packetSize * p_accumulated) / (* alpha_t_a + (airtimeSum) * (* totalTransAttempts_a));
				} else {
					expThroughput =  (packetSize * p_accumulated) / (* alpha_t_a + (* beta_a/prod_prob) + (airtimeSum) * (* totalTransAttempts_a));
				}*/
				//printf("STA %d with AP %d prob: %lf\n", sta_index, ap, p_accumulated);
				expThroughput =  (packetSize * p_accumulated) / (((ap_airtime) * (* totalTransAttempts_a)) + ((airtimeSum) * (* totalTransAttempts_a)));
				//printf("STA %d with AP %d is %lf - stats: Prob Acc.: %lf Total Attempts for STA: %d\n", sta_index, ap, expThroughput, p_accumulated, (* totalTransAttempts_a));
			}

			free(totalTransAttempts_a);
			free(alpha_t_a);
			free(beta_a);
			free(c_a);

			free(totalTransAttempts_n);
			free(alpha_t_n);
			free(beta_n);
			free(c_n);



			/*double totalCycleTimeInUs = 0;
			int totalTransAttempts = 0; 
			double beta_a = 0;
			for (int i=0; i < graph->numberOfNodes; i++){
				//if(i != sta_index){
					if(!isAP(graph, i)){
						if(graph->associationVector[i] == ap && checkConflict(topoGraph, ap, i, -82)){
						//if(graph->associationVector[i] == ap){
							numOfSTAsAssociated++;
							getNodeAvgProbability(topoGraph, graph, i, linksParams);
							int t_attempts = graph->nodeTransAttempts[i];
							if (t_attempts < 0){
								printf("t_attempts is below 0\n");
								exit(1);
							}
							totalTransAttempts += t_attempts;
							double b_s = (getExpBackoffTimeGivenAttempts(t_attempts, 9));
							beta_a += b_s;
							totalCycleTimeInUs += ap_airtime * t_attempts + b_s;
							//printf("AP AT: %lf, ATTEMPTS: %d, BO: %lf\n", ap_airtime, t_attempts, getExpBackoffTimeGivenAttempts(t_attempts, 9));
						}
					}
				//}
			}
			if(totalTransAttempts == 0){
				expThroughput = 0;
			} else {
				//printf("%d, airtimeSum=%lf airtime=%lf\n", sta_index, airtimeSum, ap_airtime);
				expThroughput =  (packetSize * p_accumulated) / (totalCycleTimeInUs + (airtimeSum - ap_airtime) * totalTransAttempts);
				//printf("totalCycleTimeInUs=%lf",totalCycleTimeInUs);
			}*/
		} else {
			//if(graph->aggregation){
				int ap = graph->associationVector[sta_index];
				
				/*double airtimeSum = (linksParams[sta_index][ap]->airtime) * S_GRAPH_MULTIPLIER;
				for (int neighbor = (long) listBegin(graph->neighborhood[sta_index]); neighbor; neighbor = (long) listNext(graph->neighborhood[sta_index])) {
					int neighborIndex = neighbor - 1;
					int neighbor_ap = graph->associationVector[neighborIndex];
					if(checkConflict(topoGraph, neighborIndex, neighbor_ap, -82)){
						airtimeSum += (linksParams[neighborIndex][neighbor_ap]->airtime) * S_GRAPH_MULTIPLIER;
					}
				}
				if(checkConflict(topoGraph, sta_index, ap, -82)){
					expThroughput =  (packetSize * p_accumulated) / (airtimeSum * numberOfTransmissions);
				} else {
					expThroughput = 0;
				}*/

				//int neighborsNumber = listLength(graph->neighborhood[sta_index]);
				/*double b_s = getExpBackoffTimeGivenAttempts(numberOfTransmissions, 9, neighborsNumber);
				double sta_airtime = linksParams[sta_index][ap]->airtime * S_GRAPH_MULTIPLIER;
				expThroughput =  (packetSize * p_accumulated) / (sta_airtime + b_s + ((airtimeSum - sta_airtime) * numberOfTransmissions));
				*/
				//PHY + DIFS + SIFS + ACK + BOFF
				//double SIFS = 16;
				//double DIFS = 34;
				//double PHY = 36;
				//double BLOCK_ACK = 32;
				//double AIRTIME = 184;

				//double sta_airtime = 144;
				double sta_airtime = getAirtime(linksParams[sta_index][ap]->airtime * S_GRAPH_MULTIPLIER, packetSize, graph->aggregation);

				double airtimeSum = 0;
				for (int neighbor = (long) listBegin(graph->neighborhood[sta_index]); neighbor; neighbor = (long) listNext(graph->neighborhood[sta_index])) {
					int neighborIndex = neighbor - 1;
					int neighbor_ap = graph->associationVector[neighborIndex];

					//WARNING: This packet size should be the one from the neighbor
					double neighbor_airtime = getAirtime(linksParams[neighborIndex][neighbor_ap]->airtime * S_GRAPH_MULTIPLIER, packetSize, graph->aggregation);

					if(checkConflict(topoGraph, neighborIndex, neighbor_ap, -82)){
						airtimeSum += neighbor_airtime;
					}	
				}

				if(checkConflict(topoGraph, sta_index, ap, -82)){
					expThroughput = (packetSize * p_accumulated) / ((sta_airtime + airtimeSum) * numberOfTransmissions);
				} else {
					expThroughput = 0;
					//printf("STA %d is zero, because it couldn't associate\n", sta_index);
				}
			/*} else {
				//Legacy (no-ampdu) uplink expression
				expThroughput =  (packetSize * p_accumulated) / (airtimeSum * numberOfTransmissions);
			}*/
		}
		//float expThroughput =  (packetSize * p_accumulated * prob_extra_tput) / (airtimeSum * numberOfTransmissions);
		//printf("%d -> %d - ExpT: %f\n", staId, ap, expThroughput);
		return expThroughput;
	} //else {
	//	printf("STA %d airtime is zero\n",sta_index);
	//} 
	return 0;
}

float sGraphGetSTABestCaseAccumulatedProbabilityGivenAP(t_graph * topoGraph, int packetSize, int sta_id, int ap_id, int channel, t_link_params *** linksParams, int downlink){
	double p = 0;
	if (downlink){
		p = getLinkSuccessProbabilityWithInterference(topoGraph, NOISE, packetSize, ap_id, sta_id, ErpOfdmRate54Mbps);
	} else {
	    p = getLinkSuccessProbabilityWithInterference(topoGraph, NOISE, packetSize, sta_id, ap_id, ErpOfdmRate54Mbps);
	}
	if(p < 0 || p > 1){
		printf("Error: probability out of range [0,1]");
		exit(1);
	} 
	double p_accumulated = p;
	int numberOfTransmissions = 1;
	for (numberOfTransmissions = 1; numberOfTransmissions <= MAX_RETRIES; numberOfTransmissions++){
		if (p_accumulated > PROB_THRESHOLD){
			break;
		} else {
			p_accumulated = p_accumulated + (1 - p_accumulated) * p;
		}
	}
	return (float) p_accumulated;
}

float sGraphGetSTABestCaseExpectedThroughputGivenAP(t_graph * topoGraph, t_sgraph * graph, int packetSize, int sta_index, int ap_id, int channel, t_link_params *** linksParams){
	//float p = calculateProbability(topoGraph, graph, sta_index, linksParams);
	int sta_id = (long) arrayGet(graph->staArray, sta_index);
	int ap = ap_id;
	//double noisePlusInterference = dbmToW(NOISE);
	//double noisePlusInterferenceIndBm = wToDBm(noisePlusInterference);
	double chunkSuccessRate = 0;
	if(graph->downlink){
		chunkSuccessRate = getLinkSuccessProbabilityWithInterference(topoGraph, NOISE, packetSize, ap, sta_id, ErpOfdmRate54Mbps);
	} else {
		chunkSuccessRate = getLinkSuccessProbabilityWithInterference(topoGraph, NOISE, packetSize, sta_id, ap, ErpOfdmRate54Mbps);
	}
	
	double p = chunkSuccessRate;
	//p = getNodeAvgProbability(topoGraph, graph, sta_index, linksParams);
	//printf("UpperProb=%f\n",p);
	if(p < 0 || p > 1){
		printf("Error: probability out of range [0,1]");
		exit(1);
	} 

	double p_accumulated = p;
	int numberOfTransmissions = 1;
	for (numberOfTransmissions = 1; numberOfTransmissions <= MAX_RETRIES; numberOfTransmissions++){
		if (p_accumulated > PROB_THRESHOLD){
			break;
		} else {
			p_accumulated = p_accumulated + (1 - p_accumulated) * p;
		}
	}

	float expThroughput = 0;

	if(graph->downlink){
		
		double ap_airtime = getAirtime(linksParams[ap][0]->airtime * S_GRAPH_MULTIPLIER, packetSize, graph->aggregation);
		int totalTransAttempts = numberOfTransmissions;
		int neighborsNumber = listLength(graph->neighborhood[ap]);

		for (int i=0; i < graph->numberOfNodes; i++){
			if(!isAP(graph, i)){
				if(i != sta_index && graph->associationVector[i] == ap && checkConflict(topoGraph, ap, i, -82)){
					totalTransAttempts += 1; //In the best case scenario, only one transmission will be needed for other STAs associated to AP.
				}
			}
		}
		if(totalTransAttempts == 0){
			expThroughput = 0;
		} else {
			// In best case, no neighbors, so don't have to consider airtime sum.
			expThroughput =  (packetSize * p_accumulated) / (((ap_airtime) * (totalTransAttempts)))  ;
		}
	} else {
		double sta_airtime = getAirtime(linksParams[sta_index][ap]->airtime * S_GRAPH_MULTIPLIER, packetSize, graph->aggregation);
		double airtimeSum = 0;
		if(checkConflict(topoGraph, sta_index, ap, -82)){
			expThroughput = (packetSize * p_accumulated) / ((sta_airtime + airtimeSum) * numberOfTransmissions);
		} else {
			expThroughput = 0;
		}
	}
	return expThroughput;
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

	for (int i = 0; i < graph->numberOfNodes; i++) {
		listFree(graph->interferingNodes[i]);
		free(graph->interferingNodes[i]);
	}

	for (int i = 0; i < graph->numberOfNodes; i++) {
		free(graph->neighborhoodMatrix[i]);
	}

	for (int i = 0; i < graph->numberOfNodes; i++) {
		free(graph->interferenceMatrix[i]);
	}

	free(graph->airtimeSum);
	free(graph->associationVector);
	free(graph->channelVector);
	free(graph->neighborhood);

	free(graph->interferingNodes);
	free(graph->nodeAvgSuccessProb);
	free(graph->nodeTransProb);
	free(graph->neighborhoodMatrix);
	free(graph->staNumPerAP);

	free(graph->nodeTransAttempts);
	free(graph->interferenceMatrix);

	free(graph->changed_neighborhood_nodes);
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

void sGraphPrintAssociations(t_sgraph * graph) {
	printf("Associations:\n");
	for (int i = 0; i < graph->numberOfNodes; i++) {
		printf("%d -> %d (CH %d)", i, graph->associationVector[i], graph->channelVector[i]);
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




