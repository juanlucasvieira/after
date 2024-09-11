#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>

#include <time.h>
#include <sys/resource.h>

#define _ISOC99_SOURCE
#include <math.h>

#include "graph.h"
#include "state.h"
#include "sgraph.h"
#include "parserOnlyPaths.h"
#include "list.h"
#include "array.h"
#include "simulationh2.h"
#include "memory.h"
#include "float.h"
#include "eliteset.h"
#include "quickSort.h"

//#include "heuristics.h"
//#include "dijkstra.h"
//#include "prefixTree.h"

//#include "evaluateSimulationAux.h"
//#include "evaluateSimulationAuxB.h"

void freeReturn(t_return * r){
	free(r->delayFlows);
	free(r->meanIntervalPerFlow);
	free(r->packetsLossPerFlow);
	free(r->optimal->timeBetweenStates);
	free(r->optimal->packetDeliveredBetweenStates);
	free(r->optimal->packetSentBetweenStates);
	free(r->optimal);
}

void freeLinkParameters(t_link_params *** linksParameters, t_graph * graph){
	for (int i = 0; i < graphSize(graph); i++) {
		for (int j = 0; j < graphSize(graph); j++) {
			free(linksParameters[i][j]);
		}
		free(linksParameters[i]);
	}
	free(linksParameters);
}

void freeArrayWithArray(t_array * p){
	for (int i = 0; i < arrayLength(p); i++) {
		t_array * a = arrayGet(p, i);
		arrayFree(a);
		free(a);
	}
	arrayFree(p);
}

t_list * buildCombinations(t_array * staArray, int sta_index, t_array * apArray, t_array * linksArray){
	t_list * combinations = listNew();
	int backwards = 0;
	for (int i = 0; i < arrayLength(apArray); i++) {
		t_array * link = arrayNew(3);
		arraySet(link, 0, arrayGet(staArray, sta_index));
		arraySet(link, 1, arrayGet(arrayGet(apArray, i),0));
		arraySet(link, 2, arrayGet(arrayGet(apArray, i),1));
		//printf("Link combination: %d -> %d - CH%d\n", (int) arrayGet(staArray, sta_index), (int) arrayGet(arrayGet(apArray, i),0), arrayGet(arrayGet(apArray, i),1));
		arraySet(linksArray, sta_index, link);
		if(sta_index + 1 < arrayLength(staArray)){
			t_list * comb_aux = buildCombinations(staArray, sta_index + 1, apArray, linksArray);
			t_array * comb;
			if(backwards){
				for (comb = listEnd(comb_aux); comb; comb = listPrev(comb_aux)) {
					listAdd(combinations, comb);
				}
				backwards = 0;
			} else {
				for (comb = listBegin(comb_aux); comb; comb = listNext(comb_aux)) { // TRANSFER from comb_aux to combinations;
					/*
					printf("********\nTransfer:\n");
					for (int j = 0; j < arrayLength(comb); j++) {
						printf("Link: %d -> %d\n", (int) arrayGet(arrayGet(comb, j), 0), (int) arrayGet(arrayGet(comb, j), 1));
					}
					*/
					listAdd(combinations, comb);
				}
				backwards = 1;
			}
			listFree(comb_aux);
			free(comb_aux);
		} else {
			/*
			printf("********\nAssociations:\n");
			for (int j = 0; j < arrayLength(linksArray); j++) {
				printf("Link: %d -> %d\n", (int) arrayGet(arrayGet(linksArray, j), 0), (int) arrayGet(arrayGet(linksArray, j), 1));
			}
			printf("********\n");
			*/
			t_array * combination = arrayNew(arrayLength(linksArray));
			arrayCopy(combination, linksArray);
			listAdd(combinations, combination);
		}
	}
	return combinations;
}

void buildSubGraph(t_graph * graph, t_array * combination, t_array * stasToConsider){
	t_array * nodesToConsider = arrayNew(graph->numberOfNodes);
	arrayClear(nodesToConsider);
	for (int i=0; i < arrayLength(stasToConsider); i++){
		if((long) arrayGet(stasToConsider,i) == 1) {
			arraySet(nodesToConsider, (long) arrayGet(arrayGet(combination, i), 0), (void *) (long) 1);
			arraySet(nodesToConsider, (long) arrayGet(arrayGet(combination, i), 1), (void *) (long) 1);
		}
	}
	printf("Nodes to consider: ");
	for (int j = 0; j < arrayLength(nodesToConsider); j++) {
		if((long) arrayGet(nodesToConsider, j) == 1){
			printf("%d, ",j);
		}
	}
	printf("\n");

	for (int j = 0; j < arrayLength(nodesToConsider) - 1; j++) {
		if((long) arrayGet(nodesToConsider, j) == 1){
			//printf("BEFORE Neighbors size: %d\n", listLength(graphGetNeighbors(graph, j)));
			for (int k = j + 1; k < arrayLength(nodesToConsider); k++) {
				if(arrayGet(nodesToConsider, k) == 0 && graphGetCost(graph,j,k) < GRAPH_INFINITY){
					//printf("Disabling link: %d <-> %d\n", j, k);
					graphDisableLink(graph, j, k);
					graphDisableLink(graph, k, j);
				}
			}
			//printf("AFTER Neighbors size: %d\n", listLength(graphGetNeighbors(graph, j)));
		}
	}	
}

void disableLinksInDifferentChannels(t_graph * graph, t_array * combination){
	for (int i=0; i < arrayLength(combination) - 1;i++){
		for (int j=i+1; j < arrayLength(combination); j++){
			if ((long) arrayGet(arrayGet(combination, i), 2) != (long) arrayGet(arrayGet(combination, j), 2)){ //Check channels
				//printf("Disabling link: %d <-> %d\n", (int) arrayGet(arrayGet(combination, i), 1), (int) arrayGet(arrayGet(combination, j), 1));
				graphDisableLink(graph, (long) arrayGet(arrayGet(combination, i), 1), (long) arrayGet(arrayGet(combination, j), 1)); //AP CH X -> AP CH Y
				//printf("Disabling link: %d <-> %d\n", (int) arrayGet(arrayGet(combination, i), 1), (int) arrayGet(arrayGet(combination, j), 0));
				graphDisableLink(graph, (long) arrayGet(arrayGet(combination, i), 1), (long) arrayGet(arrayGet(combination, j), 0)); //AP CH X -> STA CH Y
				//printf("Disabling link: %d <-> %d\n", (int) arrayGet(arrayGet(combination, i), 0), (int) arrayGet(arrayGet(combination, j), 1));
				graphDisableLink(graph, (long) arrayGet(arrayGet(combination, i), 0), (long) arrayGet(arrayGet(combination, j), 1)); //STA CH X -> AP CH Y
				//printf("Disabling link: %d <-> %d\n", (int) arrayGet(arrayGet(combination, i), 0), (int) arrayGet(arrayGet(combination, j), 0));
				graphDisableLink(graph, (long) arrayGet(arrayGet(combination, i), 0), (long) arrayGet(arrayGet(combination, j), 0)); //STA CH X -> STA CH Y

				graphDisableLink(graph, (long) arrayGet(arrayGet(combination, j), 1), (long) arrayGet(arrayGet(combination, i), 1)); //AP CH Y -> AP CH X
				graphDisableLink(graph, (long) arrayGet(arrayGet(combination, j), 1), (long) arrayGet(arrayGet(combination, i), 0)); //AP CH Y -> STA CH X
				graphDisableLink(graph, (long) arrayGet(arrayGet(combination, j), 0), (long) arrayGet(arrayGet(combination, i), 1)); //STA CH Y -> AP CH X
				graphDisableLink(graph, (long) arrayGet(arrayGet(combination, j), 0), (long) arrayGet(arrayGet(combination, i), 0)); //STA CH Y -> STA CH X
			}
		}
	}
}

t_array * buildPaths(t_array * combination){
	t_array * paths = arrayNew(arrayLength(combination));
	for (int j = 0; j < arrayLength(combination); j++) {
		t_array * aux = arrayNew(2);
		arraySet(aux, 0, (void *) (long) arrayGet(arrayGet(combination, j), 0));
		arraySet(aux, 1, (void *) (long) arrayGet(arrayGet(combination, j), 1));
		arraySet(paths, j, aux);
	}
	return paths;
}

float calculateJainFairness(float * throughputPerFlow, int staNumber){
	float throughputSum = 0;
	float sumOfSquaredThroughputs = 0;
	for (int j = 0; j < staNumber; j++) {
		float x_i = throughputPerFlow[j];
		throughputSum += x_i;
		sumOfSquaredThroughputs += x_i * x_i;
	}
	return (throughputSum * throughputSum) / (staNumber * sumOfSquaredThroughputs);
}

void printCombination(t_graph * graph, t_array * combination, t_array * packetSizes){
	printf("********\n");
	for (int j = 0; j < arrayLength(combination); j++) {
		int src = (long) arrayGet(arrayGet(combination, j), 0);
		int dst = (long) arrayGet(arrayGet(combination, j), 1);
		int ch = (long) arrayGet(arrayGet(combination, j), 2);
		int packetSize = (long) arrayGet(packetSizes, j);
		printf("Link: %d -> %d - CH%d - TX Prob: %lf\n", src, dst, ch, getLinkSuccessProbability(graph, packetSize, src, dst));
	}
	printf("********\n");
}

void printAllCombinations(t_graph * graph, t_list * combinations, t_array * packetSizes){
	t_array * combination;
	for (combination = listBegin(combinations); combination; combination = listNext(combinations)) { 
		printCombination(graph, combination, packetSizes);
	}
}

void writeCombinationToFile(t_graph * graph, t_array * combination, t_array * packetSizes, t_array * txDurations, t_array * flowTimes, char * filepath){
	FILE *fptr;
	printf("Writing combination to file: %s\n",filepath);
	fptr = fopen(filepath,"w");
	if(fptr == NULL) {
      printf("Error writing combination to file!");   
      exit(1);             
   	}
	fprintf(fptr,"Flows\n");
	for (int j = 0; j < arrayLength(combination); j++) {
		int src = (long) arrayGet(arrayGet(combination, j), 0);
		int dst = (long) arrayGet(arrayGet(combination, j), 1);
		int packetSize = ((long) arrayGet(packetSizes, j)) / 8;
		int txDuration = (long) arrayGet(txDurations, j);
		int flowTime = (long) arrayGet(flowTimes, j);
		double packetIntervalInSeconds = flowTime * txDuration / ((double) GRAPH_MULTIPLIER * 1000000);
		fprintf(fptr, "%d %d %d %lf\n", src, dst, packetSize, packetIntervalInSeconds);
	}
	fclose(fptr);
	free(filepath);
}

void printCombinationWithResults(t_graph * graph, t_array * combination, float * resultExp, float * resultSim, t_array * packetSizes){
	printf("********\n");
	for (int j = 0; j < arrayLength(combination); j++) {
		int src = (long) arrayGet(arrayGet(combination, j), 0);
		int dst = (long) arrayGet(arrayGet(combination, j), 1);
		int ch = (long) arrayGet(arrayGet(combination, j), 2);
		int packetSize = (long) arrayGet(packetSizes, j);
		printf("%d -> %d | CH%d | Prob=%.4lf | GRH-EXP=%.4f | GRH-SIM=%.4f | Diff=%.4f\n", src, dst, ch, getLinkSuccessProbability(graph, packetSize, src, dst), resultExp[j], resultSim[j], resultExp[j] - resultSim[j]);
	}
	printf("********\n");
}

void printBaselineCombinationWithResults(t_graph * graph, t_array * combination, float * resultSim, t_array * packetSizes){
	printf("Baseline:\n");
	printf("********\n");
	for (int j = 0; j < arrayLength(combination); j++) {
		int src = (long) arrayGet(arrayGet(combination, j), 0);
		int dst = (long) arrayGet(arrayGet(combination, j), 1);
		int ch = (long) arrayGet(arrayGet(combination, j), 2);
		int packetSize = (long) arrayGet(packetSizes, j);
		printf("%d -> %d | CH%d | Prob=%.4lf | GRH-SIM=%.4f\n", src, dst, ch, getLinkSuccessProbability(graph, packetSize, src, dst), resultSim[j]);
	}
	printf("********\n");
}

void calculateLinkParameters(t_graph * graph, int src, int dst, int packetSize, int txDuration, t_link_params *** linksParams){
	//double cost = (double) graphGetCost(graph, src, dst);
	//if(cost < GRAPH_MULTIPLIER){
	//	printf("Error: Cost is less than the GRAPH_MULTIPLIER - Src: %d Dst: %d Cost: %lf\n", src, dst, cost);
	//	exit(1);
	//}
	//double p = (double) GRAPH_MULTIPLIER / cost;
	double p = getLinkSuccessProbability(graph, packetSize, src, dst);
	double nr = ((p * (1 + (1-p) * (2 + (1-p) * 3))) + 4 * (1-p) * (1-p) * (1-p));
	double tmp = (1-sqrt(p));
	double z = (packetSize * (1 - (tmp)*(tmp)*(tmp)*(tmp)))/round(nr);
	double airtime = (txDuration/1000000.0);
	//double airtime = (txDuration/1000000.0) * (nr/round(nr));
	//printf("Z: %lf, AT: %lf\n", z, airtime);
	//int * parameters;
	//MALLOC(parameters, sizeof(int) * 2);
	//parameters[0] = (int) round(z * GRAPH_MULTIPLIER);
	//parameters[1] = (int) round(airtime * GRAPH_MULTIPLIER);
	//return parameters; //RETURN Z and AIRTIME 

	linksParams[src][dst]->zvalue = z;
	linksParams[src][dst]->airtime = airtime;
	linksParams[dst][0]->zvalue = z;
	linksParams[dst][0]->airtime = airtime;
	//printf("%d -> %d - P: %f,  Z: %f, AT: %f\n", src, dst, p, linksParams[src][dst]->zvalue, linksParams[src][dst]->airtime);
}

float getGenerationRate(int flow, t_array * packetSizes, t_array * txDurations, t_array * flowTimes){
	int packetSize = (long) arrayGet(packetSizes, flow);
	int txDuration = (long) arrayGet(txDurations, flow);
	int flowTime = (long) arrayGet(flowTimes, flow);
	float rate = ((float) packetSize/(float) (flowTime * txDuration)) * (float) GRAPH_MULTIPLIER;
	//printf("Flow %d Generation Rate: %f", flow, rate);
	return rate;
}

float getExpectedThroughputLimitedByGenerationRate(int flow, t_array * packetSizes, t_array * txDurations, t_array * flowTimes, t_sgraph * sgraph, t_graph * topoGraph, t_link_params *** linksParameters){
	//float expectedResult = sGraphGetSTAExpectedThroughput(sgraph, flow, linksParameters);
	float expectedResult = sGraphGetSTAExpectedThroughputBasedOnInterference(topoGraph, sgraph, packetSizes, flow, linksParameters);
	float genRate = getGenerationRate(flow,packetSizes,txDurations,flowTimes);
	//printf("Flow %d | Calculated Throughput: %f | Generation Rate: %f\n", flow ,expectedResult, genRate);
	return (genRate < expectedResult) ? genRate : expectedResult; //Use Generation Rate if Maximum Achievable Throughput is above Generation
}

float getBestExpectedThroughputLimitedByGenerationRateGivenAP(int flow, t_array * packetSizes, t_array * txDurations, int ap_id, int channel, t_array * flowTimes, t_sgraph * sgraph, t_graph * topoGraph, t_link_params *** linksParameters){
	float expectedResult = sGraphGetSTABestCaseExpectedThroughputGivenAP(topoGraph, sgraph, (long) arrayGet(packetSizes, flow), flow, ap_id, channel, linksParameters);
	float genRate = getGenerationRate(flow,packetSizes,txDurations,flowTimes);
	return (genRate < expectedResult) ? genRate : expectedResult; //Use Generation Rate if Maximum Achievable Throughput is above Generation
}

double getAttemptsTotalAirTime(t_graph * graph, t_array * link, int txDuration, int packetSize){
	int src = (long) arrayGet(link, 0);
	int dst = (long) arrayGet(link, 1);
	//double p = (double) GRAPH_MULTIPLIER / (double) graphGetCost(graph, src, dst);
	double p = getLinkSuccessProbability(graph, packetSize, src, dst);
	double nr = ((p * (1 + (1-p) * (2 + (1-p) * 3))) + 4 * (1-p) * (1-p) * (1-p));
	double airtime = (txDuration/1000000.0) * (nr/round(nr));
	//printf("P: %lf, NR: %lf, Air: %lf, TOTAL: %lf\n", p, nr, airtime, airtime*round(nr));
	//return airtime * round(nr);
	return airtime;
}

void calculateUpperThresholds(float * upperThresholds, t_graph * graph, t_array * paths, t_array * txDurations, t_array * packetSizes){

	int * linkIndexBase;
	int numberOfFlows;
	numberOfFlows = arrayLength(paths);
	MALLOC(linkIndexBase, sizeof(int) * numberOfFlows);
	t_graph * conflict;
	conflict = simulationConflictGraph(graph, paths, linkIndexBase);
	//graphPrint(conflict);
	t_list * neighbors;
	//int * upperThresholds;
	//MALLOC(upperThresholds, sizeof(int) * numberOfFlows);
	int * link;
	for (int i = 0; i < numberOfFlows; i++) {

		int packetSize = (long) arrayGet(packetSizes, i);

		neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, i, 0));
		
		double airtimesSum = 0;
		for (link = listBegin(neighbors); link; link = listNext(neighbors)) {
			airtimesSum += getAttemptsTotalAirTime(graph, arrayGet(paths, *link), (long) arrayGet(txDurations, *link), packetSize);
		}

		//double p = (double) GRAPH_MULTIPLIER / (double) graphGetCost(graph, (int) arrayGet(arrayGet(paths, i),0), (int) arrayGet(arrayGet(paths, i),1));
		double p = getLinkSuccessProbability(graph, packetSize, (long) arrayGet(arrayGet(paths, i),0), (long) arrayGet(arrayGet(paths, i),1));
		double nr = ((p * (1 + (1-p) * (2 + (1-p) * 3))) + 4 * (1-p) * (1-p) * (1-p));

		//double uppT = ((packetSize / airtimesSum) * (1 - ((1-p)*(1-p)*(1-p)*(1-p))));
		double uppT = (1/round(nr)) * ((packetSize / airtimesSum) * (1 - ((1-sqrt(p))*(1-sqrt(p))*(1-sqrt(p))*(1-sqrt(p)))));
		//double uppT = (packetSize / airtimesSum);
		//printf("ATS: %lf, S: %d, 1 - (1- sqrt(Prob))^4: %lf, THRESH: %d\n", airtimesSum, packetSize, (1 - ((1-p)*(1-p)*(1-p)*(1-p))), (int) round(uppT));
		upperThresholds[i] = (float) (uppT / 1000000.0);
		//printf("Flow %d upper threshold: %ld\n", i, (int) round(uppT));
	}
	//return upperThresholds;
}

//t_list * getCurrentAssociation(t_array * currentPaths, t_array * apArray) {
t_array * getCurrentAssociation(t_array * currentPaths, t_array * apArray) {
	//t_list * combinations = listNew();
	t_array * linksArray = arrayNew(arrayLength(currentPaths));
	for (int j = 0; j < arrayLength(currentPaths); j++) {
		int sta = (long) arrayGet(arrayGet(currentPaths,j),0);
		int ap = (long) arrayGet(arrayGet(currentPaths,j),1);
		for (int k = 0; k < arrayLength(apArray); k++) {
			//printf("STA: %d - AP: %d - APARRAYAP: %d\n", sta, ap, (int) arrayGet(arrayGet(apArray,k),0));
			if(ap == (long) arrayGet(arrayGet(apArray,k),0)){
				t_array * link = arrayNew(3);
				arraySet(link, 0, (void *) (long) sta);
				arraySet(link, 1, (void *) (long) ap);
				arraySet(link, 2, arrayGet(arrayGet(apArray, k),1));
				arraySet(linksArray, j, link);
			}
		}
	}
	//listAdd(combinations, linksArray);
	//return combinations;
	return linksArray;
}

t_array * subArray(t_array * array, t_array * changed_indexes){
	int arrSize = 0;
	for (int j = 0; j < arrayLength(changed_indexes); j++) {
		if((long) arrayGet(changed_indexes,j) == 1) arrSize++;
	}
	t_array * arr = arrayNew(arrSize);
	int aux = 0;
	for (int j = 0; j < arrayLength(changed_indexes); j++) {
		if((long) arrayGet(changed_indexes,j) == 1){
			arraySet(arr, aux, arrayGet(array, j));
			aux++;
		}
	}
	return arr;
}

int checkEqualArray(t_array * arr1, t_array * arr2){
	if (arrayLength(arr1) != arrayLength(arr2)) {
		return 0;
	}
	//printf("[");
	//for (int c = 0; c < arrayLength(arr1); c++) {
	//	printf("%d | %d , ", arrayGet(arr1, c), arrayGet(arr2, c));
	//}
	//printf("]\n");
	for (int c = 0; c < arrayLength(arr1); c++) {
		if (arrayGet(arr1, c) != arrayGet(arr2, c)){
			return 0;
		}
	}
	return 1;
}

/* Returns value in range [0,n-1] inclusive */
int getRandomRange(int n)
{
    int limit;
    int r;
    limit = RAND_MAX - (RAND_MAX % n);
    while((r = rand()) >= limit);

	//unsigned int r;
    //FILE *f;
    //f = fopen("/dev/random", "r");
    //fread(&r, sizeof(r), 1, f);
    //fclose(f);

    return r % n;
}

int checkWhichLinkHasChanged(t_array * prev_combination, t_array * combination){
	for (int j = 0; j < arrayLength(combination); j++) {
		int dst = (long) arrayGet(arrayGet(combination, j), 1);
		int p_dst = (long) arrayGet(arrayGet(prev_combination, j), 1);
		if(dst != p_dst){
			return j;
		}
	}
	return -1;
}

char * concatString(char * str1, char * str2){
	char * filename;
	int max_char =  128;
	MALLOC(filename, sizeof(char) * max_char);
	if (max_char < strlen(str1) + 1 ) {
        printf("Concat String error: Name '%s' is too long\n", str1);
        exit(1);
    }
	strncpy(filename, str1, sizeof(char) * max_char);
	if (max_char < (strlen(filename) + strlen(str2) + 1) ) {
        printf("Concat String error: Final size of filename is too long!\n");
        exit(1);
    }
	strncat(filename, str2, sizeof(char) * (max_char - strlen(filename)));
	//printf("Concatenated: %s\n", filename);
	return filename;
}

int isChangeWithinSameChannel(t_array * prev_combination, t_array * combination, int changedIndex){
	return ((long) arrayGet(arrayGet(prev_combination, changedIndex), 2) == (long) arrayGet(arrayGet(combination, changedIndex), 2));
}

void updateSTAAssociation(t_graph * graph, t_sgraph * summationGraph, t_array * combination, int changedIndex, t_link_params *** linksParameters, t_array * packetSizes, t_array * txDurations){
	int src = (long) arrayGet(arrayGet(combination, changedIndex), 0);
	int dst = (long) arrayGet(arrayGet(combination, changedIndex), 1);
	int ch = (long) arrayGet(arrayGet(combination, changedIndex), 2);
	if(linksParameters[src][dst]->zvalue < 0){
		calculateLinkParameters(graph, src, dst, (long) arrayGet(packetSizes, changedIndex), (long) arrayGet(txDurations, changedIndex), linksParameters);
	}
	sGraphChangeAssociation(graph, summationGraph, changedIndex, dst, ch, linksParameters);
}

void runPartialSimulation(float * result, t_graph * graph, t_array * combination, t_array * packetSizes, t_array * txDurations, t_array * flowTimes, t_array * changed_indexes, int light, int verbose, int downlink){
	t_return * r;
	t_array * paths = buildPaths(combination);
	t_array * subPaths = subArray(paths, changed_indexes);
	if(verbose){
		if (light) {
			printf("Partial Light Simulation with nodes [");
		} else {
			printf("Partial Simulation with nodes [");
		}
		for(int i=0; i < arrayLength(subPaths); i++){
			if(i == arrayLength(subPaths) - 1){
				printf("%ld",(long) arrayGet(arrayGet(subPaths,i),0));
			} else {
				printf("%ld, ",(long) arrayGet(arrayGet(subPaths,i),0));
			}
		}
		printf("] >\n");
	}
	//buildSubGraph(graph, combination, changed_indexes);
	if(arrayLength(subPaths) > 0){
		t_array * flowTimesSubArray = subArray(flowTimes, changed_indexes);
		t_array * txDurationsSubArray = subArray(txDurations, changed_indexes);

		// Invert when using downlink
		if (downlink){
			for (int i = 0; i < arrayLength(subPaths); i++) {
				int n1_id = (long) arrayGet(arrayGet(subPaths, i), 0);
				int n2_id = (long) arrayGet(arrayGet(subPaths, i), 1);
				arraySet(arrayGet(subPaths, i), 0, (void *) (long) n2_id);
				arraySet(arrayGet(subPaths, i), 1, (void *) (long) n1_id);
			}
		}

		if(light) r = simulationSimulateLight(graph, subPaths, flowTimesSubArray, txDurationsSubArray);
		else r = simulationSimulate(graph, subPaths, flowTimesSubArray, txDurationsSubArray);
		int result_index = 0;
		for(int i=0; i < arrayLength(changed_indexes); i++){
			//printf("Changed index %d: value %d\n",i, arrayGet(changed_indexes, i));
			if(arrayGet(changed_indexes, i) > 0){
				result[i] = ((long) arrayGet(packetSizes, i)) / (r->meanIntervalPerFlow[result_index] * ((long) arrayGet(txDurations, i))) * GRAPH_MULTIPLIER;
				//printf("Result of flow %d: %f\n", i , result[i]);
				result_index++;
			}
		}
		if(verbose){
			if(r->isOptimal) printf(" Optimal.\n");
			else printf("Approximated!\n");
		}
		freeReturn(r);
		free(r);
		arrayFree(flowTimesSubArray);
		arrayFree(txDurationsSubArray);
		free(flowTimesSubArray);
		free(txDurationsSubArray);
	}
	freeArrayWithArray(paths);
	free(paths);
	arrayFree(subPaths);
	free(subPaths);
	//graphReenableAll(graph);
}

/*
int partition(float * a, int * b, int l, int u) { // B is the array of AP IDs
	float v, temp;
	int v2, temp2;
	int i,j;
	v=a[l];
	v2=b[l];
	i=l;
	j=u+1;
	do {
		do {
		i++;
		//while(i<=u && a[i] < v); //Ascending order
		} while(i<=u && a[i] > v); //Descending order
		do
		j--;
		//while(v < a[j]);
		while(v > a[j]);
		if(i < j) {
			temp=a[i];
			a[i]=a[j];
			a[j]=temp;
			temp2=b[i];
			b[i]=b[j];
			b[j]=temp2;
		}
	} while(i < j);
	a[l]=a[j];
	a[j]=v;
	b[l]=b[j];
	b[j]=v2;
	return(j);
}

void quick_sort(float * a, int * b, int l, int u) {
	int j;
	if(l<u) {
		j=partition(a, b, l, u);
		quick_sort(a, b, l, j-1);
		quick_sort(a, b, j+1, u);
	}
}
*/

void runFullSimulation(float * result, t_graph * graph, t_array * combination, t_array * packetSizes, t_array * txDurations, t_array * flowTimes, int downlink){
	t_return * r;
	t_array * paths;
	paths = buildPaths(combination);
	disableLinksInDifferentChannels(graph, combination);
	if (downlink){
		for (int i = 0; i < arrayLength(paths); i++) {
			int n1_id = (long) arrayGet(arrayGet(paths, i), 0);
			int n2_id = (long) arrayGet(arrayGet(paths, i), 1);
			arraySet(arrayGet(paths, i), 0, (void *) (long) n2_id);
			arraySet(arrayGet(paths, i), 1, (void *) (long) n1_id);
		}
	}
	r = simulationSimulate(graph, paths, flowTimes, txDurations);
	for(int i=0; i < arrayLength(flowTimes); i++){
		result[i] = ((long) arrayGet(packetSizes, i)) / (r->meanIntervalPerFlow[i] * ((long) arrayGet(txDurations, i))) * GRAPH_MULTIPLIER;
	}
	freeReturn(r);
	free(r);
	freeArrayWithArray(paths);
	free(paths);
	graphReenableAll(graph);
}

void buildSGraphAndRunPartialAfter(float * simulationResult, t_array * combination, t_array * staArray, t_array * apArray, t_graph * topoGraph, t_link_params *** linksParameters, t_array * packetSizes, t_array * txDurations, t_array * flowTimes, int lightSimulation, int verbose, int downlink, int aggregation){
	t_sgraph * sGraph = sGraphNew(staArray, apArray, downlink, aggregation);

	sGraph->conflictThreshold = -100;

	t_list * unprocessed_stas = listNew();
	for (int i = 0; i < arrayLength(combination); i++) {
		listAdd(unprocessed_stas, (void *) (long) (i + 1));

		int src = (long) arrayGet(arrayGet(combination, i), 0);
		int dst = (long) arrayGet(arrayGet(combination, i), 1);
		if(linksParameters[src][dst]->zvalue < 0){
			calculateLinkParameters(topoGraph, src, dst, (long) arrayGet(packetSizes, i), (long) arrayGet(txDurations, i), linksParameters);
		}
		//updateSTAAssociation(topoGraph, sGraph, combination, i, linksParameters, packetSizes, txDurations);
	}

	sGraphAddAllFromCombination(combination, topoGraph, sGraph);

	t_array * conflicting_associations = arrayNew(arrayLength(staArray));
	arrayClear(conflicting_associations);
	while(listLength(unprocessed_stas) > 0){
		listBegin(unprocessed_stas);
		int sta_index = ((long) listCurrent(unprocessed_stas)) - 1;
		listDelCurrent(unprocessed_stas);
		sGraphMarkConflictArray(conflicting_associations, sGraph, sta_index); // STAMP Conflict array with conflicts
		runPartialSimulation(simulationResult, topoGraph, combination, packetSizes, txDurations, flowTimes, conflicting_associations, lightSimulation, verbose, downlink); //CALL AFTER FOR NEW CONFLICTING SET
		for (int j = 0; j < arrayLength(conflicting_associations); j++) {
			if((long) arrayGet(conflicting_associations,j) == 1) {
				listDel(unprocessed_stas, (void *) (long) (j + 1));
			}
		}
		arrayClear(conflicting_associations);
	}
	arrayFree(conflicting_associations);
	free(conflicting_associations);
	listFreeWithData(unprocessed_stas);
	free(unprocessed_stas);

	sGraphFree(sGraph);
	free(sGraph);

	//for (int f = 0; f < sGraph->numberOfNodes; f++) {
	//	expectedResult[f] = getExpectedThroughputLimitedByGenerationRate(f, packetSizes, txDurations, flowTimes, sGraph, linksParameters);
	//}
}

void buildSGraphAndGetExpThroughput(float * result, t_array * combination, t_array * staArray, t_array * apArray, int downlink, t_graph * topoGraph, t_link_params *** linksParameters, t_array * packetSizes, t_array * txDurations, t_array * flowTimes, int aggregation){
	t_sgraph * sGraph = sGraphNew(staArray, apArray, downlink, aggregation);

	//sGraph->conflictThreshold = -100;

	for (int i = 0; i < arrayLength(combination); i++) {
		int src = (long) arrayGet(arrayGet(combination, i), 0);
		int dst = (long) arrayGet(arrayGet(combination, i), 1);
		if(linksParameters[src][dst]->zvalue < 0){
			calculateLinkParameters(topoGraph, src, dst, (long) arrayGet(packetSizes, i), (long) arrayGet(txDurations, i), linksParameters);
		}
		//updateSTAAssociation(topoGraph, sGraph, combination, i, linksParameters, packetSizes, txDurations);
	}

	sGraphAddAllFromCombination(combination, topoGraph, sGraph);
	updateAllAirTimesAndProbabilities(topoGraph, sGraph, linksParameters);

	for (int f = 0; f < arrayLength(staArray); f++) {
		result[f] = getExpectedThroughputLimitedByGenerationRate(f, packetSizes, txDurations, flowTimes, sGraph, topoGraph, linksParameters);
	}

	sGraphFree(sGraph);
	free(sGraph);
}

void fillCombinationFromSGraph(t_sgraph * sgraph, t_array * combination){
	for (int j = 0; j < arrayLength(combination); j++) {
		int sta = sGraphGetStaID(sgraph, j);
		int ap = sGraphGetCurrentAssociation(sgraph, j);
		int channel = sGraphGetCurrentChannel(sgraph, j);
		t_array * association = arrayNew(3);
		arraySet(association, 0, (void *) (long) sta);
		arraySet(association, 1, (void *) (long) ap);
		arraySet(association, 2, (void *) (long) channel);
		arraySet(combination, j, association);
	}
}

void initializeCombination(t_array * combination){
	for (int j = 0; j < arrayLength(combination); j++) {
		t_array * association = arrayNew(3);
		arraySet(association, 0, (void *) (long) j);
		arraySet(association, 1, (void *) (long) -1);
		arraySet(association, 2, (void *) (long) -1);
		arraySet(combination, j, association);
	}
}

void updateCombinationFromSGraph(t_sgraph * sgraph, t_array * combination, int station_index){
	int sta = sGraphGetStaID(sgraph, station_index);
	int ap = sGraphGetCurrentAssociation(sgraph, station_index);
	int channel = sGraphGetCurrentChannel(sgraph, station_index);
	t_array * association = arrayGet(combination, station_index);
	arraySet(association, 0, (void *) (long) sta);
	arraySet(association, 1, (void *) (long) ap);
	arraySet(association, 2, (void *) (long) channel);
	arraySet(combination, station_index, association);
}

int getStaChannelFromCombination(t_array * combination, int station_index){
	t_array * association = arrayGet(combination, station_index);
	int ch = (long) arrayGet(association, 2);
	return ch;
}

void runSplitSimulationForGivenStations(float * result, t_graph * topoGraph, t_sgraph * sgraph, t_array * combination, t_array * stations, t_array * packetSizes, t_array * txDurations, t_array * flowTimes, int lightSimulation, int verbose, int downlink){
	
	t_array * conflicting_associations = arrayNew(sgraph->numberOfNodes);
	arrayClear(conflicting_associations);
	
	t_list * unprocessed_stas = listNew();
	for (int j = 0; j < sgraph->numberOfNodes; j++){
		if((long) arrayGet(stations,j) == 1){
			listAdd(unprocessed_stas, (void *) (long) (j + 1));
		}
	}

	while(listLength(unprocessed_stas) > 0){
		listBegin(unprocessed_stas);
		int sta_index = ((long) listCurrent(unprocessed_stas)) - 1;
		//printf("STA INDEX %d\n",sta_index);
		listDelCurrent(unprocessed_stas);
		sGraphMarkConflictArray(conflicting_associations, sgraph, sta_index); // STAMP Conflict array with conflicts
		//arraySet(conflicting_associations, sta_index, 1); //Add changed association to the recalculation array (conflict array)
		runPartialSimulation(result, topoGraph, combination, packetSizes, txDurations, flowTimes, conflicting_associations, lightSimulation, verbose, downlink); //CALL AFTER FOR NEW CONFLICTING SET
		for (int j = 0; j < arrayLength(conflicting_associations); j++) {
			if((long) arrayGet(conflicting_associations,j) == 1) {
				listDel(unprocessed_stas, (void *) (long) (j + 1));
			}
		}
		arrayClear(conflicting_associations);
	}
	listFreeWithData(unprocessed_stas);
}

void runSplitSimulationForChannelTransition(float * result, t_graph * topoGraph, t_array * combination, int oldChannel, int newChannel, int numberOfNodes, t_array * packetSizes, t_array * txDurations, t_array * flowTimes, int lightSimulation, int verbose, int downlink){
	t_array * conflicting_associations = arrayNew(numberOfNodes);
	arrayClear(conflicting_associations);

	int atLeastOneStation = 0;
	if(oldChannel != -1 && oldChannel != newChannel){
		for (int j = 0; j < arrayLength(combination); j++){
			if(getStaChannelFromCombination(combination, j) == oldChannel){
				arraySet(conflicting_associations, j, (void *) (long) 1);
				atLeastOneStation = 1;
			}
		}
		if(atLeastOneStation){
			//printf("Running for channel %d", oldChannel);
			runPartialSimulation(result, topoGraph, combination, packetSizes, txDurations, flowTimes, conflicting_associations, lightSimulation, verbose, downlink);
			arrayClear(conflicting_associations);
		}
	}

	for (int j = 0; j < arrayLength(combination); j++){
		if(getStaChannelFromCombination(combination, j) == newChannel){
			arraySet(conflicting_associations, j, (void *) (long) 1);
		}
	}
	//printf("Running for channel %d", newChannel);
	runPartialSimulation(result, topoGraph, combination, packetSizes, txDurations, flowTimes, conflicting_associations, lightSimulation, verbose, downlink);
	arrayFree(conflicting_associations);
	free(conflicting_associations);
}


void runSplitSimulationForAllStations(float * result, t_graph * topoGraph, t_sgraph * sgraph, t_array * combination, t_array * packetSizes, t_array * txDurations, t_array * flowTimes, int verbose, int downlink){
	t_array * changed_associations = arrayNew(sgraph->numberOfNodes);
	arrayClear(changed_associations);

	for (int j = 0; j < arrayLength(changed_associations); j++) arraySet(changed_associations, j, (void *) (long) 1);
	runSplitSimulationForGivenStations(result, topoGraph, sgraph, combination, changed_associations, packetSizes, txDurations, flowTimes, 0, verbose, downlink);
}

void localSearch(t_array * staArray, t_array * apArray, t_sgraph * sGraph, float * currentResult, t_graph * topoGraph, t_link_params *** linksParameters, t_array * packetSizes, t_array * txDurations, t_array * flowTimes, int avoidZeroProbLink, int forceAfterUse, float timeLimitInSeconds, float * baseCombinationExpResult, int baselinePrunning, int probBasedPrunning, int downlink){
	
	clock_t begin = clock();
	int ls_iterations = 0;
	int best_found_in_iteration = 0;
	float bestThroughput = 0;

	int numberOfStas = arrayLength(staArray);

	for (int f = 0; f < numberOfStas; f++) {
		bestThroughput += currentResult[f];
	}

	float * bestResultInSta;
	t_array * combination;
	if (forceAfterUse){
		combination = arrayNew(numberOfStas);
		fillCombinationFromSGraph(sGraph, combination);
		MALLOC(bestResultInSta, sizeof(float) * numberOfStas);
	}

	//printf("Local search start. Initial Solution Throughput:%f\n",bestThroughput);

	float * channels;
	int * ap_indexes;
	MALLOC(channels, arrayLength(apArray) * sizeof(float));
	MALLOC(ap_indexes, arrayLength(apArray) * sizeof(int));
	for (int z = 0; z < arrayLength(apArray); z++) {
		ap_indexes[z] = z;
		channels[z] = (long) arrayGet(arrayGet(apArray, z), 1);
	}
	quickSort(channels, ap_indexes, 0, arrayLength(apArray) - 1, 0);	
	
	int best_last_sta_index = -1;
	int best_last_ap_index = -1;
	int hasChanged = 1;
	while (hasChanged) {
		hasChanged = 0;
		for (int j = 0; j < numberOfStas; j++) {
			int selected_sta_index = j;
			int selected_sta_id = (long) arrayGet(staArray,j);
			//printf("Selected STA: %d\n", selected_sta_id);
			if (forceAfterUse) memcpy(bestResultInSta, currentResult, numberOfStas * sizeof(float));
			int bestAp = sGraphGetCurrentAssociation(sGraph, selected_sta_index);
			int bestApCh = sGraphGetCurrentChannel(sGraph, selected_sta_index);
			float currSTAThroughput = getExpectedThroughputLimitedByGenerationRate(selected_sta_id, packetSizes, txDurations, flowTimes, sGraph, topoGraph, linksParameters);
			int previousBestAp = bestAp;
			int oldCH = bestApCh;
			int last_ap_tested = -1;
			for (int k = 0; k < arrayLength(apArray); k++) {
				if (timeLimitInSeconds >= 0 && (double)(clock() - begin) / CLOCKS_PER_SEC > timeLimitInSeconds){
					break;
				}
				//if (hasChanged == 0 && selected_sta_index == best_last_sta_index && k == best_last_ap_index){
				if (hasChanged == 0 && selected_sta_index == best_last_sta_index && ap_indexes[k] == best_last_ap_index){
					break;
				}
				int ap_id = (long) arrayGet(arrayGet(apArray, ap_indexes[k]), 0);
				//int ap_id = (long) arrayGet(arrayGet(apArray, k),0);
				if(ap_id != bestAp && ap_id != previousBestAp){
				//if(ap_id != bestAp){
				//if(k != bestAp){
					int ch_num = (long) arrayGet(arrayGet(apArray, ap_indexes[k]), 1);
					//int ch_num = (long) arrayGet(arrayGet(apArray, k), 1);
					if(linksParameters[selected_sta_id][ap_id]->zvalue < 0){
						calculateLinkParameters(topoGraph, selected_sta_id, ap_id, (long) arrayGet(packetSizes, selected_sta_index), (long) arrayGet(txDurations, selected_sta_index), linksParameters);
					}
					//printf("Z value: %f", linksParameters[selected_sta_id][ap_id]->zvalue);

					//if (linksParameters[selected_sta_id][ap_id]->zvalue * 2 < linksParameters[selected_sta_id][bestAp]->zvalue){
					//	continue;
					//}

					if(avoidZeroProbLink && linksParameters[selected_sta_id][ap_id]->zvalue < 1){ // Skip if link has a delivery probability of almost zero!
						continue;
					}
					
					//if((!avoidZeroProbLink) || linksParameters[selected_sta_id][ap_id]->zvalue >= 8000){

					float prob_without_interference = sGraphGetSTABestCaseAccumulatedProbabilityGivenAP(topoGraph, (long) arrayGet(packetSizes, selected_sta_index), selected_sta_id, ap_id, ch_num, linksParameters, sGraph->downlink);

					//printf("Prob with no interference %f\n",prob_without_interference);
					if (probBasedPrunning && prob_without_interference < 0.9){
						float prob_without_interference_best_ap = sGraphGetSTABestCaseAccumulatedProbabilityGivenAP(topoGraph, (long) arrayGet(packetSizes, selected_sta_index), selected_sta_id, bestAp, bestApCh, linksParameters, sGraph->downlink);
						if (prob_without_interference < prob_without_interference_best_ap){
							continue;
						}
					}

					float exp_t_without_interference = getBestExpectedThroughputLimitedByGenerationRateGivenAP(selected_sta_index, packetSizes, txDurations, ap_id, ch_num, flowTimes, sGraph, topoGraph, linksParameters);
					
					if (currSTAThroughput > exp_t_without_interference){
						//printf("Current STA throughput  %f better than No Interference Throughput %f\n", currSTAThroughput, exp_t_without_interference);
						continue;
					}

					if (baselinePrunning && baseCombinationExpResult[selected_sta_index] > exp_t_without_interference){
						continue;
					}

					//float fTest = getBestExpectedThroughputLimitedByGenerationRateGivenAP(selected_sta_id, packetSizes, txDurations, ap_id, ch_num, flowTimes, sGraph, topoGraph, linksParameters);
					//printf("Value=%f UpperLimit=%f\n", flowThroughput, fTest);

					sGraphChangeAssociation(topoGraph, sGraph, selected_sta_index, ap_id, ch_num, linksParameters);
					last_ap_tested = ap_id;
					float aggThroughput = 0;
					//float aggThrTest = 0;
					ls_iterations += 1;
					if (forceAfterUse){
						updateCombinationFromSGraph(sGraph, combination, selected_sta_index);
						runSplitSimulationForChannelTransition(currentResult, topoGraph, combination, oldCH, ch_num, sGraph->numberOfNodes, packetSizes, txDurations, flowTimes, 1, 0, downlink);
						oldCH = ch_num;
						//if(k==0) arraySet(changed_associations, selected_sta_index, (void *) (long) 1);
						//runSplitSimulationForGivenStations(simulationResult, topoGraph, sGraph, combination, changed_associations, packetSizes, txDurations, flowTimes, 1);
						//sGraphMarkConflictArray(changed_associations, sGraph, selected_sta_index);
						for (int f = 0; f < numberOfStas; f++) aggThroughput += currentResult[f];
					} else {
						for (int f = 0; f < numberOfStas; f++) {
							//aggThroughput += sGraphGetSTAExpectedThroughput(sGraph, f, linksParameters);
							float flowThroughput = getExpectedThroughputLimitedByGenerationRate(f, packetSizes, txDurations, flowTimes, sGraph, topoGraph, linksParameters);
							//float fTest = getBestExpectedThroughputLimitedByGenerationRateGivenAP(f, packetSizes, txDurations, ap_id, ch_num, flowTimes, sGraph, topoGraph, linksParameters);
							//printf("Value=%f UpperLimit=%f\n", flowThroughput, fTest);
							//postChangeResults[f] = flowThroughput;
							//if (selected_sta_index == f){
							//	printf("Current STA Tput  %f vs No Interference Tput %f vs PBE Tput %f\n", currSTAThroughput, exp_t_without_interference, flowThroughput);
							//}
							aggThroughput += flowThroughput;
						}
					}
					
					//sGraphPrintAssociations(sGraph);
					//sgraph_hash_storage[getSGraphUID(sGraph, arrayLength(apArray))] = aggThroughput;
					//printf("SGRAPH UID=%ld AGG=%f, AGG2=%f, STA=%d, AP=%d\n", getSGraphUID(sGraph, arrayLength(apArray)), aggThroughput, aggThrTest, selected_sta_id, k);
					//printf("Local Search Iteration=%d STA=%d AP=%d IAGGT=%f BAGGT=%f\n", ls_iterations, selected_sta_id, ap_id, aggThroughput, bestThroughput);						
					if(aggThroughput > bestThroughput){
						//if (postChangeResults[selected_sta_id] < 0.1 && initialResults[selected_sta_id] > postChangeResults[selected_sta_id]) {
						//	printf("Avoiding Zero Throughput for STA:%d AP:%d -> %d | %f -> %f\n", selected_sta_id, bestAp, ap_id, initialResults[selected_sta_id], postChangeResults[selected_sta_id]);
						//} else {
							//printf("New Best Agg Throughput found! STA:%d AP:%d -> %d | AGG: %f -> %f\n",selected_sta_id, bestAp, ap_id, bestThroughput, aggThroughput);
							if(forceAfterUse) memcpy(bestResultInSta, currentResult, numberOfStas * sizeof(float));
							bestThroughput = aggThroughput;
							best_found_in_iteration = ls_iterations;
							bestAp = ap_id;
							bestApCh = ch_num;
							hasChanged = 1;
							best_last_sta_index = selected_sta_index;
							//best_last_ap_index = k;
							best_last_ap_index = ap_indexes[k];
						//}
					}
				}
			}
			if (last_ap_tested != bestAp){ //This saves execution time by avoiding updating S-Graph if the last ap tested is the best
				sGraphChangeAssociation(topoGraph, sGraph, selected_sta_index, bestAp, bestApCh, linksParameters);
			}
			if (forceAfterUse){
				memcpy(currentResult, bestResultInSta, numberOfStas * sizeof(float));
				updateCombinationFromSGraph(sGraph, combination, selected_sta_index);
				//runSplitSimulationForChannelTransition(currentResult, topoGraph, combination, oldCH, bestApCh, sGraph->numberOfNodes, packetSizes, txDurations, flowTimes, 1, 0);
				//runSplitSimulationForGivenStations(simulationResult, topoGraph, sGraph, combination, changed_associations, packetSizes, txDurations, flowTimes, 1);
				//arrayClear(changed_associations);
			}
			if(hasChanged == 0 && best_last_sta_index == selected_sta_index){
				break;
			}
		}
	}

	if (!forceAfterUse){
		for (int f = 0; f < arrayLength(staArray); f++) {
			currentResult[f] = getExpectedThroughputLimitedByGenerationRate(f, packetSizes, txDurations, flowTimes, sGraph, topoGraph, linksParameters);
		}
	}

	if (forceAfterUse){
		free(bestResultInSta);
		arrayFree(combination);
		free(combination);
	}
	
	free(channels);
	free(ap_indexes);

	printf("Time Local Search: %lf (%d iterations - best found in %d-th iteration)\n", (double)(clock() - begin) / CLOCKS_PER_SEC, ls_iterations, best_found_in_iteration);
}

double * alternativeGreedyRandomizedHeuristicLocalSearchComparison(float * withLocalSearchResult, float * noLocalSearchResult, t_array * combination, t_array * lSCombination, float alpha, t_array * staArray, t_array * apArray, t_sgraph * sgraph, t_graph * topoGraph, t_link_params *** linksParameters, t_array * packetSizes, t_array * txDurations, t_array * flowTimes, int verbose, int enableLocalSearch, int avoidZeroProbLink, float lsTimeLimit, float * baseCombinationExpResult, int baselinePrunning, int probBasedPrunning, int downlink, int aggregation){
	
	double * executionTimes;
	MALLOC(executionTimes, 2 * sizeof(double));
	
	t_list * unallocated_stas = listNew(); // S set
	for (int j = 0; j < arrayLength(staArray); j++) {
		listAdd(unallocated_stas, (void *) (long) (j + 1)); //Initialize list with all stations
	}

	double time_spent_to_build_solution = 0;
	clock_t begin = clock();
	float * results;
	int * ap_indexes;
	MALLOC(results, arrayLength(apArray) * sizeof(float));
	MALLOC(ap_indexes, arrayLength(apArray) * sizeof(int));
	
	while(listLength(unallocated_stas) > 0){
		//printf("List Length: %d\n", listLength(unallocated_stas));
		int selected_list_index = getRandomRange(listLength(unallocated_stas));
		listBegin(unallocated_stas);
		for (int j = 0; j < selected_list_index; j++) listNext(unallocated_stas);
		int selected_sta_index = ((long) listCurrent(unallocated_stas)) - 1;
		int selected_sta_id = (long) arrayGet(staArray,selected_sta_index);
		//printf("Selected STA: %d\n", selected_sta_id);
		for (int k = 0; k < arrayLength(apArray); k++) {
			int ap_id = (long) arrayGet(arrayGet(apArray,k),0);
			int ch_num = (long) arrayGet(arrayGet(apArray,k),1);
			if(linksParameters[selected_sta_id][ap_id]->zvalue < 0){
				calculateLinkParameters(topoGraph, selected_sta_id, ap_id, (long) arrayGet(packetSizes, selected_sta_index), (long) arrayGet(txDurations, selected_sta_index), linksParameters);
			}
			if(avoidZeroProbLink && linksParameters[selected_sta_id][ap_id]->zvalue < 1){ // Link has a delivery probability of almost zero!
				results[k] = -1;
			} else {
				//printf("Trying with AP: %d - ", ap_id);
				sGraphChangeAssociation(topoGraph, sgraph, selected_sta_index, ap_id, ch_num, linksParameters);
				//SAVE AGG THROUGHPUT TO LIST
				float aggThroughput = 0;
				for (int f = 0; f < arrayLength(staArray); f++) {
					//aggThroughput += sGraphGetSTAExpectedThroughput(sgraph, f, linksParameters);
					aggThroughput += getExpectedThroughputLimitedByGenerationRate(f, packetSizes, txDurations, flowTimes, sgraph, topoGraph, linksParameters);
				}
				results[k] = aggThroughput;
			}
			ap_indexes[k] = k;
			//printf("Result: %f - AP_IDX: %d\n", results[k], ap_indexes[k]);
		}
		quickSort(results, ap_indexes, 0, arrayLength(apArray) - 1, 1);
		//printf("Ordered results:\n");
		//for (int f = 0; f < arrayLength(apArray); f++) {
		//	printf("Result: %f - AP_IDX: %d\n", results[f], ap_indexes[f]);
		//}
		float min = results[arrayLength(apArray)-1];
		if(avoidZeroProbLink){
			for (int i = arrayLength(apArray) - 1; i > 0; i--){
				min = results[i];
				if(min > 0) break;
			}
		}
		float max = results[0];
		float lim = min + (max - min) * (1-alpha);
		//printf("Range: [%f, %f] - Lim: %f\n", min, max, lim);
		int lim_index = 0;
		float value = max;
		while(value >= lim && lim_index < arrayLength(apArray)){
			value = results[++lim_index];
		}
		lim_index--;
		//printf("Maximum Index to consider: %d\n", lim_index);
		int selected_among_best = 0;
		if(lim_index > 0){
			selected_among_best = getRandomRange(lim_index + 1);
		}
		//printf("selected_among_best %d\n", selected_among_best);
		int selected_best_ap = (long) arrayGet(arrayGet(apArray, ap_indexes[selected_among_best]), 0);
		int channel = (long) arrayGet(arrayGet(apArray, ap_indexes[selected_among_best]), 1);
		//printf("Selected \"BEST\" Association %d\n", selected_best_ap);
		sGraphChangeAssociation(topoGraph, sgraph, selected_sta_index, selected_best_ap, channel, linksParameters);
		listDelCurrent(unallocated_stas);
	}
	listFree(unallocated_stas);
	clock_t end = clock();
	time_spent_to_build_solution = (double)(end - begin) / CLOCKS_PER_SEC;

	double time_spent_no_local_search = 0;
	begin = clock();
	for (int f = 0; f < arrayLength(staArray); f++) {
		//noLocalSearchResult[f] = sGraphGetSTAExpectedThroughput(sgraph, f, linksParameters);
		noLocalSearchResult[f] = getExpectedThroughputLimitedByGenerationRate(f, packetSizes, txDurations, flowTimes, sgraph, topoGraph, linksParameters);
		withLocalSearchResult[f] = noLocalSearchResult[f];
	}

	for (int j = 0; j < arrayLength(staArray); j++) {
		t_array * association = arrayNew(3);
		arraySet(association, 0, (void *) (long) sGraphGetStaID(sgraph, j));
		arraySet(association, 1, (void *) (long) sGraphGetCurrentAssociation(sgraph, j));
		arraySet(association, 2, (void *) (long) sGraphGetCurrentChannel(sgraph, j));
		arraySet(combination, j, association);
	}
	end = clock();
	time_spent_no_local_search = time_spent_to_build_solution + ((double)(end - begin) / CLOCKS_PER_SEC);

	double time_spent_local_search = 0;

	if(enableLocalSearch){
		begin = clock();
		localSearch(staArray, apArray, sgraph, withLocalSearchResult, topoGraph, linksParameters, packetSizes, txDurations, flowTimes, avoidZeroProbLink, 0, lsTimeLimit, baseCombinationExpResult, baselinePrunning, probBasedPrunning, downlink);
	
		for (int j = 0; j < arrayLength(staArray); j++) {
			t_array * association = arrayNew(3);
			arraySet(association, 0, (void *) (long) sGraphGetStaID(sgraph, j));
			arraySet(association, 1, (void *) (long) sGraphGetCurrentAssociation(sgraph, j));
			arraySet(association, 2, (void *) (long) sGraphGetCurrentChannel(sgraph, j));
			arraySet(lSCombination, j, association);
		}

		end = clock();
		time_spent_local_search = time_spent_to_build_solution + ((double)(end - begin) / CLOCKS_PER_SEC);
	}

	executionTimes[0] = time_spent_no_local_search;
	executionTimes[1] = time_spent_local_search;

	return executionTimes;
}

double greedyRandomizedHeuristic(float * simulationResult, float * expectedResult, t_array * combination, float alpha, t_array * staArray, t_array * apArray, t_sgraph * sgraph, t_graph * topoGraph, t_link_params *** linksParameters, t_array * packetSizes, t_array * txDurations, t_array * flowTimes, int verbose, int enableAfter, int enableLocalSearch, int avoidZeroProbLink, int forceAfterUse, float lsTimeLimit, t_array * baseCombination, int baselineAsFirstSolution, float * baseCombinationExpResult, int baselinePrunning, int probBasedPrunning, int downlink, int aggregation){
	//clock_t begin2 = clock();

	if(!baselineAsFirstSolution){
	
		t_list * unallocated_stas = listNew(); // S set
		for (int j = 0; j < arrayLength(staArray); j++) {
			listAdd(unallocated_stas, (void *) (long) (j + 1)); //Initialize list with all stations
		}

		//t_array * changed_associations;
		int oldCH = -1;
		if (forceAfterUse){
			//changed_associations = arrayNew(arrayLength(staArray));
			//arrayClear(changed_associations);
			//sgraph->conflictThreshold = -100; // Relax threshold to keep track of interferences.
			memset(expectedResult, 0, arrayLength(staArray) * sizeof(float));
			//for (int f = 0; f < arrayLength(staArray); f++) expectedResult[f] = 0;
			initializeCombination(combination);
		} 

		float * results;
		int * ap_indexes;
		MALLOC(results, arrayLength(apArray) * sizeof(float));
		MALLOC(ap_indexes, arrayLength(apArray) * sizeof(int));
		
		while(listLength(unallocated_stas) > 0){
			//printf("List Length: %d\n", listLength(unallocated_stas));
			int selected_list_index = getRandomRange(listLength(unallocated_stas));
			listBegin(unallocated_stas);
			for (int j = 0; j < selected_list_index; j++) listNext(unallocated_stas);
			int selected_sta_index = ((long) listCurrent(unallocated_stas)) - 1;
			int selected_sta_id = (long) arrayGet(staArray,selected_sta_index);
			//if (forceAfterUse) printf("Selected STA: %d - STA Throughput with", selected_sta_id);
			int last_tested_ap = -1;
			for (int k = 0; k < arrayLength(apArray); k++) {
				int ap_id = (long) arrayGet(arrayGet(apArray,k),0);
				int ch_num = (long) arrayGet(arrayGet(apArray,k),1);
				if(linksParameters[selected_sta_id][ap_id]->zvalue < 0){
					calculateLinkParameters(topoGraph, selected_sta_id, ap_id, (long) arrayGet(packetSizes, selected_sta_index), (long) arrayGet(txDurations, selected_sta_index), linksParameters);
				}

				if(avoidZeroProbLink && linksParameters[selected_sta_id][ap_id]->zvalue <= 1){ // Link cannot send a single bit!
					results[k] = -1;
				} else {
					//if (forceAfterUse) printf("Trying with AP: %d - ", ap_id);
					sGraphChangeAssociation(topoGraph, sgraph, selected_sta_index, ap_id, ch_num, linksParameters);
					last_tested_ap = ap_id;
					//SAVE AGG THROUGHPUT TO LIST
					float aggThroughput = 0;

					if (forceAfterUse){
						//if(k==0) arraySet(changed_associations, selected_sta_index, (void *) (long) 1);
						updateCombinationFromSGraph(sgraph, combination, selected_sta_index);
						//runSplitSimulationForGivenStations(simulationResult, topoGraph, sgraph, combination, changed_associations, packetSizes, txDurations, flowTimes, verbose);
						//sGraphMarkConflictArray(changed_associations, sgraph, selected_sta_index);
						runSplitSimulationForChannelTransition(expectedResult, topoGraph, combination, oldCH, ch_num, sgraph->numberOfNodes, packetSizes, txDurations, flowTimes, 1, 0, downlink);
						oldCH = ch_num;
						for (int f = 0; f < arrayLength(staArray); f++) aggThroughput += expectedResult[f];
					} else {
						for (int f = 0; f < arrayLength(staArray); f++) {
							//aggThroughput += sGraphGetSTAExpectedThroughput(sgraph, f, linksParameters);
							float flowThroughput = getExpectedThroughputLimitedByGenerationRate(f, packetSizes, txDurations, flowTimes, sgraph, topoGraph, linksParameters);
							if(selected_sta_index == f){
								//printf(" AP %d=%.4f,", ap_id, flowThroughput);
								//if(flowThroughput < 0.001) {
								//	aggThroughput = -10000;
								//}
							}
							aggThroughput += flowThroughput;
						}
					}
					results[k] = aggThroughput;
				}
				
				ap_indexes[k] = k;
				//printf("Result: %f - AP_IDX: %d\n", results[k], ap_indexes[k]);
			}
			//printf("\n");
			quickSort(results, ap_indexes, 0, arrayLength(apArray) - 1, 1);
			//printf("Ordered results:\n");
			//for (int f = 0; f < arrayLength(apArray); f++) {
			//	printf("Result: %f - AP_IDX: %d - AP_ID: %d\n", results[f], ap_indexes[f], arrayGet(arrayGet(apArray, ap_indexes[f]), 0));
			//}
			float min = results[arrayLength(apArray)-1];
			if(avoidZeroProbLink){
				for (int i = arrayLength(apArray) - 1; i >= 0; i--){
					min = results[i];
					if(min > 0) break;
				}
			}
			float max = results[0];
			float lim = min + (max - min) * (1-alpha);
			//printf("Range: [%f, %f] - Lim: %f\n", min, max, lim);
			int lim_index = 0;
			float value = max;
			while(value >= lim && ++lim_index < arrayLength(apArray)){
				value = results[lim_index];
			}
			lim_index--;
			//printf("Maximum Index to consider: %d\n", lim_index);
			int selected_among_best = 0;
			if(lim_index > 0){
				selected_among_best = getRandomRange(lim_index + 1);
			}
			//printf("selected_among_best %d\n", selected_among_best);
			int selected_best_ap = (long) arrayGet(arrayGet(apArray, ap_indexes[selected_among_best]), 0);
			int channel = (long) arrayGet(arrayGet(apArray, ap_indexes[selected_among_best]), 1);
			//printf("STA %d Selected \"BEST\" Association %d with Throughput:%f\n",selected_sta_id, selected_best_ap, results[selected_among_best]);
			if (last_tested_ap != selected_best_ap){
				sGraphChangeAssociation(topoGraph, sgraph, selected_sta_index, selected_best_ap, channel, linksParameters);
			}
			listDelCurrent(unallocated_stas);
			if (forceAfterUse){
				updateCombinationFromSGraph(sgraph, combination, selected_sta_index);
				//runSplitSimulationForGivenStations(simulationResult, topoGraph, sgraph, combination, changed_associations, packetSizes, txDurations, flowTimes, verbose);
				//arrayClear(changed_associations);
				runSplitSimulationForChannelTransition(expectedResult, topoGraph, combination, oldCH, channel, sgraph->numberOfNodes, packetSizes, txDurations, flowTimes, 1, 0, downlink);
			}
		}
		listFree(unallocated_stas);
		free(unallocated_stas);
		free(results);
		free(ap_indexes);
		if(!forceAfterUse){
			for (int f = 0; f < arrayLength(staArray); f++) {
				expectedResult[f] = getExpectedThroughputLimitedByGenerationRate(f, packetSizes, txDurations, flowTimes, sgraph, topoGraph, linksParameters);
			}
		}

	} else {
		printf("Considering baseline as first solution\n");
		for (int j = 0; j < arrayLength(baseCombination); j++) {
			updateSTAAssociation(topoGraph, sgraph, baseCombination, j, linksParameters, packetSizes, txDurations);
		}
	}

	if(enableLocalSearch){
		localSearch(staArray, apArray, sgraph, expectedResult, topoGraph, linksParameters, packetSizes, txDurations, flowTimes, avoidZeroProbLink, forceAfterUse, lsTimeLimit, baseCombinationExpResult, baselinePrunning, probBasedPrunning, downlink);
	}

	
	////float agg = 0;
	//for (int f = 0; f < arrayLength(staArray); f++) {
		////expectedResult[f] = sGraphGetSTAExpectedThroughput(sgraph, f, linksParameters);
		//expectedResult[f] = getExpectedThroughputLimitedByGenerationRate(f, packetSizes, txDurations, flowTimes, sgraph, linksParameters);

		////agg += expectedResult[f];
	//}
	
	//clock_t end2 = clock();
	//printf("Time GRH-EXP: %fs , %f clocks\n",(double)(end2 - begin2) / CLOCKS_PER_SEC, (double)(end2 - begin2));
	//printf("AGG GRH-EXP %f\n", agg);

	// Here, all STAs should be assigned to an AP.
	// BUILD a partial combination based on conflicts and call partial simulation
	//t_list * unprocessed_stas = listNew(); // S set
	//t_array * combination = arrayNew(arrayLength(staArray));

	fillCombinationFromSGraph(sgraph, combination);

/*
	for (int j = 0; j < arrayLength(staArray); j++) {
		listAdd(unprocessed_stas, (void *) (long) (j + 1)); // Initialize list with all stations
		int sta = sGraphGetStaID(sgraph, j);
		int ap = sGraphGetCurrentAssociation(sgraph, j);
		int channel = sGraphGetCurrentChannel(sgraph, j);
		t_array * association = arrayNew(3);
		arraySet(association, 0, (void *) (long) sta);
		arraySet(association, 1, (void *) (long) ap);
		arraySet(association, 2, (void *) (long) channel);
		arraySet(combination, j, association);
	}
*/

	if(verbose){
		printf("Generated combination:\n");
		printCombination(topoGraph, combination, packetSizes);
	}

	if(!enableAfter){
		return 0;
	}
	
//	t_array * conflicting_associations = arrayNew(arrayLength(staArray));
//	arrayClear(conflicting_associations);

	// float * simulationResult;
	// MALLOC(simulationResult, sizeof(float) * arrayLength(flowTimes));

	double time_spent_sim_grh = 0;
	clock_t begin = clock();

	//if(forceAfterUse){
	buildSGraphAndRunPartialAfter(simulationResult, combination, staArray, apArray, topoGraph, linksParameters, packetSizes, txDurations, flowTimes, 1, verbose, downlink, aggregation);
	//} else {
	//	runSplitSimulationForAllStations(simulationResult, topoGraph, sgraph, combination, packetSizes, txDurations, flowTimes, verbose);
	//}

	//AVG btw GRH-E and GRH-S
	//for (int r = 0; r < arrayLength(staArray); r++){
	//	simulationResult[r] = (simulationResult[r] + expectedResult[r]) / 2;
	//}

	clock_t end = clock();
	/*
	for (int j = 0; j < arrayLength(staArray); j++) listAdd(unprocessed_stas, (void *) (long) (j + 1));
	while(listLength(unprocessed_stas) > 0){
		listBegin(unprocessed_stas);
		int sta_index = ((long) listCurrent(unprocessed_stas)) - 1;
		//printf("STA INDEX %d\n",sta_index);
		listDelCurrent(unprocessed_stas);
		sGraphMarkConflictArray(conflicting_associations, sgraph, sta_index); // STAMP Conflict array with conflicts
		//arraySet(conflicting_associations, sta_index, 1); //Add changed association to the recalculation array (conflict array)
		runPartialSimulation(simulationResult, topoGraph, combination, packetSizes, txDurations, flowTimes, conflicting_associations, verbose); //CALL AFTER FOR NEW CONFLICTING SET
		for (int j = 0; j < arrayLength(conflicting_associations); j++) {
			if((long) arrayGet(conflicting_associations,j) == 1) {
				listDel(unprocessed_stas, (void *) (long) (j + 1));
			}
		}
		arrayClear(conflicting_associations);
	}
	*/

	time_spent_sim_grh = (double)(end - begin) / CLOCKS_PER_SEC;
	//listFreeWithData(unprocessed_stas);
	return time_spent_sim_grh;
}

int fillIfBestThroughput(t_array * bestCombination, float * bestThroughput, t_array * combination, float * resultPerFlow){
	float aggResult = 0;
	for (int f = 0; f < arrayLength(combination); f++) {
		aggResult += resultPerFlow[f];
	}
	if(aggResult > *bestThroughput){
		* bestThroughput = aggResult;
		//t_array * aux = arrayNew(arrayLength(combination));
		//arrayCopy(aux, combination);
		//printf("NEW BEST\n");
		for (int f = 0; f < arrayLength(combination); f++) {
			//t_array * aux = arrayGet(combination,f);
			//int sta = (int) arrayGet(aux, 0);
			//int ap = (int) arrayGet(aux, 1);
			//int channel = (int) arrayGet(aux, 2);
			//t_array * newArray = arrayNew(3);
			//arraySet(newArray, 0, sta);
			//arraySet(newArray, 1, ap);
			//arraySet(newArray, 2, channel);
			//arraySet(bestCombination,f, newArray);
			arraySet(bestCombination,f,arrayGet(combination,f));
		}
		return 1;
	}
	return 0;
	//return bestThroughput;
}

float getAggregatedResult(float * resultPerFlow, int numberOfFlows){
	float aggResult = 0;
	for (int f = 0; f < numberOfFlows; f++) {
		aggResult += resultPerFlow[f];
	}
	return aggResult;
}



int main(int argc, char ** argv) {
	int hashSize = 39887;
	int N = 10;
	int grh_sim_N_limit = -1;
	int timeLimitedGRHExpHeuristic = 0;
	int timeLimitedLSC = 0;
	float alpha = 0.3;
	float eliteSetSizeFactor = 0;
	int enableAfter = 0;
	int enableAfterFull = 0;
	int enableExaustiveSearch = 0;
	int enableLocalSearch = 0;
	int baselineOnly = 0;
	int avoidZeroProbLink = 0;
	int forceAfter = 0;
	int writeToFileEachNSolution = 0;
	int downlink = 0;
	int aggregation = 1;
	int * currentNode;
	int i, j;
	t_graph * graph;
	t_list * parsedPathList;
	t_array * currentPaths;
	//t_return * r;
	t_list * parsedPath;
	t_array * newPath;
	struct rusage usage;
	t_list * flt;
	t_array * flowTimes;
	int * currentFlt;

	int skipBaseline = 0;
	int skipStandalone = 1;
	int considerBaselineAsSolution = 0;
	int baselineAsFirstSolution = 0;
	int baselinePrunning = 0;
	int probBasedPrunning = 0;

	t_list * ftx;
	t_array * txDurations;
	int * currentTxTime;
	t_list * psizes;
	t_array * packetSizes;
	int * currentPacketSize;

	t_list * stas, * aps;
	int * currentSta;
	t_array * apArray;
	t_array * staArray;
	t_array * linksArray;
	t_list * allCombinations;

	float maxTimeForLS = -1;

	char * topoFileName;
	int topoFileSet = 0;

	char * resultPath;
	int resultPathSet = 0;

	int verbose = 0;

	long unsigned seed;

	seed = time(0);

	printf("Flags: ");
	int token_index = 1;
	while(token_index < argc){
		printf("%s ", argv[token_index]);
		if (token_index == argc - 1) {
			topoFileName = argv[token_index];
			topoFileSet = 1;
		} else if (argv[token_index][0] == '-') {
			//if (argv[token_index][0] == '-') {
			//printf("%s\n",argv[token_index]);
			if (argv[token_index][1] == 'p' && argv[token_index][2] == 'b' && argv[token_index][3] == 'p') {
                probBasedPrunning = 1;
            } else if (argv[token_index][1] == 'p') {
				token_index++;
				resultPath = argv[token_index];
				resultPathSet = 1;
            } else if (argv[token_index][1] == 'v') {
				verbose = 1;
			} else if (argv[token_index][1] == 'd') {
				downlink = 1;
			} else if (argv[token_index][1] == 's') {
				token_index++;
				long unsigned long_var;
				if (token_index < argc && sscanf (argv[token_index], "%lu", &long_var) != 1) {
    				fprintf(stderr, "Invalid seed: %s\n",argv[token_index]);
					exit(-1);
				}
				seed = long_var;
			} else if (argv[token_index][1] == 'n' && argv[token_index][2] == 'a') {
                aggregation = 0;
            }  else if (argv[token_index][1] == 'n') {
				token_index++;
				int intvar = -1;
				if (token_index < argc && sscanf (argv[token_index], "%i", &intvar) != 1) {
    				fprintf(stderr, "Number of repetitions must be an integer. Invalid parameter: %s\n",argv[token_index]);
					exit(-1);
				}
                if (intvar > 0) {
					N = intvar;
					if (grh_sim_N_limit < 0) grh_sim_N_limit = N;
				}
            } else if (argv[token_index][1] == 'g' && argv[token_index][2] == 's' && argv[token_index][3] == 'l') {
				token_index++;
				int intvar = -1;
				if (token_index < argc && sscanf (argv[token_index], "%i", &intvar) != 1) {
    				fprintf(stderr, "GRH-SIM N limit must be an integer. Invalid parameter: %s\n",argv[token_index]);
					exit(-1);
				}
                if (intvar > 0) grh_sim_N_limit = intvar;
            } else if (argv[token_index][1] == 'h' && argv[token_index][2] == 't' && argv[token_index][3] == 'l') {
                timeLimitedGRHExpHeuristic = 1;
            } else if (argv[token_index][1] == 'l' && argv[token_index][2] == 's' && argv[token_index][3] == 'c') {
                timeLimitedGRHExpHeuristic = 1;
				timeLimitedLSC = 1;
            } else if (argv[token_index][1] == 'l' && argv[token_index][2] == 's' && argv[token_index][3] == 'm' && argv[token_index][4] == 't') {
                token_index++;
				float floatvar = -1;
				if (token_index < argc && sscanf (argv[token_index], "%f", &floatvar) != 1) {
    				fprintf(stderr, "Max total time for local search must be a float, positive number (seconds)! Invalid parameter: %s\n",argv[token_index]);
					exit(-1);
				}
				maxTimeForLS = floatvar;
            } else if (argv[token_index][1] == 'l' && argv[token_index][2] == 's') {
                enableLocalSearch = 1;
            } else if (argv[token_index][1] == 'b' && argv[token_index][2] == 'p') {
                baselinePrunning = 1;
            }else if (argv[token_index][1] == 'c' && argv[token_index][2] == 'b' && argv[token_index][3] == 'a' && argv[token_index][4] == 's') {
                considerBaselineAsSolution = 1;
            } else if (argv[token_index][1] == 'b' && argv[token_index][2] == 'a' && argv[token_index][3] == 'f' && argv[token_index][4] == 's') {
                baselineAsFirstSolution = 1;
            } else if (argv[token_index][1] == 'a') {
				token_index++;
				float floatvar = -1;
				if (token_index < argc && sscanf (argv[token_index], "%f", &floatvar) != 1) {
    				fprintf(stderr, "Alpha factor must be a float! Invalid parameter: %s\n",argv[token_index]);
					exit(-1);
				}
                if (floatvar >= 0 && floatvar <= 1) alpha = floatvar;
				else {
					fprintf(stderr, "Alpha factor must be a number between 0 and 1! Invalid parameter: %s\n",argv[token_index]);
					exit(-1);
				}
			} else if (argv[token_index][1] == 'e' && argv[token_index][2] == 's' && argv[token_index][3] == 'f') {
				token_index++;
				float floatvar = -1;
				if (token_index < argc && sscanf (argv[token_index], "%f", &floatvar) != 1) {
    				fprintf(stderr, "Elite set size factor must be a float! Invalid parameter: %s\n",argv[token_index]);
					exit(-1);
				}
                if (floatvar >= 0 && floatvar <= 1) eliteSetSizeFactor = floatvar;
				else {
					fprintf(stderr, "Elite set size factor must be a number between 0 and 1! Invalid parameter: %s\n",argv[token_index]);
					exit(-1);
				}
            } else if (argv[token_index][1] == 'e' && argv[token_index][2] == 'a') {
                enableAfter = 1;
            } else if (argv[token_index][1] == 'f' && argv[token_index][2] == 'a') {
                enableAfter = 1;
				forceAfter = 1;
            } else if (argv[token_index][1] == 'e' && argv[token_index][2] == 's') {
                enableExaustiveSearch = 1;
            } else if (argv[token_index][1] == 'e' && argv[token_index][2] == 'f' && argv[token_index][3] == 'a') {
                enableAfterFull = 1;
            } else if (argv[token_index][1] == 'w' && argv[token_index][2] == 'i' && argv[token_index][3] == 's') {
                writeToFileEachNSolution = 1;
            } else if (argv[token_index][1] == 'b' && argv[token_index][2] == 'o') {
                baselineOnly = 1;
            } else {
                printf("Invalid option: %s\n", argv[token_index]);
                fprintf(stderr, "Use: %s [-n <NumberOfRepetitions] [-a <AlphaFactor>] [-ea] [-efa] <topo-file>\n", argv[0]);
				exit(1);
            }
		} else {
			printf("Invalid option: %s\n", argv[token_index]);
			fprintf(stderr, "Use: %s [-n <NumberOfRepetitions] [-a <AlphaFactor>] [-ea] [-efa] <topo-file>\n", argv[0]);
			exit(1);
		}
		token_index++;
	}
	printf("\n");

	srand(seed); // Initialize with seed

	if (!topoFileSet) {
		printf("Topology file must be specified!\n");
		fprintf(stderr, "Use: %s [-n <NumberOfRepetitions] [-a <AlphaFactor>] [-ea] [-efa] <topo-file>\n", argv[0]);
		exit(1);
	}

	//if(downlink && !baselineOnly){
	//	printf("Downlink is only supported with baselineOnly option (and only for PBE).");
	//}

	printf("Seed: %lu\n", seed);
	printf("Heuristic Parameters: N=%d, Alpha=%.1f\n",N,alpha);
	if(eliteSetSizeFactor > 0) printf("Elite Set Enabled. Size Factor=%.1f\n",eliteSetSizeFactor);
	if(enableLocalSearch) printf("Local Search Enabled\n");
	printf("Topology File Location: %s\n",topoFileName);
	printf("Mode: %s\n", (downlink==1) ? "downlink" : "uplink");

	//exit(0);

	graph = parserParse(topoFileName, & stas, & aps, & parsedPathList, & flt, & ftx, & psizes);

	staArray = arrayNew(listLength(stas));
	apArray = arrayNew(listLength(aps));
	linksArray = arrayNew(listLength(stas));

	int index = 0;
	for (currentSta = listBegin(stas); currentSta; currentSta = listNext(stas)) {
		//printf(">>>> %d", (void *) ((unsigned long) (* currentAp)));
		arraySet(staArray, index, (void *) ((unsigned long) (* currentSta)));
		index++;
	}
	index = 0;
	t_array * ap_channel_tuple;
	for (ap_channel_tuple = listBegin(aps); ap_channel_tuple; ap_channel_tuple = listNext(aps)) {

		//printf("AP: %d - CH%d\n", (int) arrayGet(ap_channel_tuple, 0), (int) arrayGet(ap_channel_tuple, 1));
		arraySet(apArray, index, ap_channel_tuple);
		index++;
	}

	if (enableExaustiveSearch){
		allCombinations = buildCombinations(staArray, 0, apArray, linksArray);
		printf("%d combinations were generated for %d stations and %d APs.\n", listLength(allCombinations), arrayLength(staArray), arrayLength(apArray));
	}

	//printAllCombinations(graph, allCombinations);

		
	//exit(0);

	currentPaths = arrayNew(listLength(parsedPathList));

	flowTimes = arrayNew(listLength(flt));
	listBegin(flt);

	txDurations = arrayNew(listLength(ftx));
	listBegin(ftx);

	packetSizes = arrayNew(listLength(psizes));
	listBegin(psizes);

	i = 0;

	for (parsedPath = listBegin(parsedPathList); parsedPath; parsedPath = listNext(parsedPathList)) {

		currentFlt = listCurrent(flt);
		arraySet(flowTimes, i, (void *) ((unsigned long) (* currentFlt))); // atribui o intevalo do fluxo

		currentTxTime = listCurrent(ftx);
		arraySet(txDurations, i, (void *) ((unsigned long) (* currentTxTime))); // atribui o tempo de transmissao de um frame

		currentPacketSize = listCurrent(psizes);
		arraySet(packetSizes, i, (void *) ((unsigned long) (* currentPacketSize))); // atribui o tamanho do pacote

		j = 0;
		newPath = arrayNew(listLength(parsedPath));
		for (currentNode = listBegin(parsedPath); currentNode; currentNode = listNext(parsedPath)) {
			arraySet(newPath, j++, (void *) ((unsigned long) (* currentNode)));
		}

		listFreeWithData(parsedPath);
		arraySet(currentPaths, i++, newPath);
		listNext(flt);
		listNext(ftx);
		listNext(psizes);
	}
	listFreeWithData(flt);
	free(flt);
	listFreeWithData(ftx);
	free(ftx);
	listFreeWithData(psizes);
	free(psizes);
	listFreeWithData(parsedPathList);
	free(parsedPathList);
		
#ifdef OLD

	printf("Trying path set:\n");
	for (i = 0; i < arrayLength(currentPaths); i++) {

		for (j = 0; j < arrayLength(arrayGet(currentPaths, i)); j++) {
			
			printf("%lu ", (unsigned long) arrayGet(arrayGet(currentPaths, i), j));
		}
		printf("\n");
	}
fflush(stdout);
#endif

	/*
	printf("Original Cost:%d\n", graphGetCost(graph,0,3));
	graphDisableLink(graph,0,3);
	graphPrint(graph);
	printf("Altered Cost:%d\n", graphGetCost(graph,0,3));
	graphReenableAll(graph);
	printf("Restored Graph:\n");
	graphPrint(graph);
	printf("Restored Cost:%d\n", graphGetCost(graph,0,3));
	exit(0);
	*/

	//allCombinations = getCurrentAssociation(currentPaths, apArray); //ENABLE TO RUN ONLY ONE SIMULATION, WITHOUT COMBINING

	//t_array * bestCombination;
	//float bestThroughput = 0;
	t_array * combination;
	//float * bestFlows;
	//MALLOC(bestFlows, sizeof(float) * arrayLength(flowTimes));

	//int threshold_violations = 0;
	//int prunnedCombinations = 0;

	t_link_params *** linksParameters;

	MALLOC(linksParameters, graphSize(graph) * sizeof(t_link_params **));
	for (int i = 0; i < graphSize(graph); i++) {
		MALLOC(linksParameters[i], graphSize(graph) * sizeof(t_link_params *));
		for (int j = 0; j < graphSize(graph); j++) {
			MALLOC(linksParameters[i][j], 2 * sizeof(t_link_params));
			linksParameters[i][j]->zvalue = -1;
		}
	}

	if(baselineOnly){
		t_array * baseCombination = getCurrentAssociation(currentPaths, apArray); //ENABLE TO RUN ONLY ONE SIMULATION, WITHOUT COMBINING
		float * baseCombinationResult;
		MALLOC(baseCombinationResult, sizeof(float) * arrayLength(flowTimes));
		clock_t begin = clock();
		//buildSGraphAndRunPartialAfter(baseCombinationResult, baseCombination, staArray, graph, linksParameters, packetSizes, txDurations, flowTimes, 0, verbose);
		if(forceAfter){
			buildSGraphAndRunPartialAfter(baseCombinationResult, baseCombination, staArray, apArray, graph, linksParameters, packetSizes, txDurations, flowTimes, 0, verbose, downlink, aggregation);
		} else {
			buildSGraphAndRunPartialAfter(baseCombinationResult, baseCombination, staArray, apArray, graph, linksParameters, packetSizes, txDurations, flowTimes, 1, verbose, downlink, aggregation);
		}
		clock_t end = clock();
		double total_time_spent_sim = (double)(end - begin) / CLOCKS_PER_SEC;
		//for (int i = 1; i <= 11; i +=5){
		//	runSplitSimulationForChannelTransition(baseCombinationResult, graph, baseCombination, -1, i, arrayLength(baseCombination), packetSizes, txDurations, flowTimes, 0, verbose);
		//}

		float * baseCombinationHeuristicResult;
		MALLOC(baseCombinationHeuristicResult, sizeof(float) * arrayLength(flowTimes));
		begin = clock();
		if (forceAfter) {
			buildSGraphAndRunPartialAfter(baseCombinationHeuristicResult, baseCombination, staArray, apArray, graph, linksParameters, packetSizes, txDurations, flowTimes, 1, verbose, downlink, aggregation);
		} else {
			buildSGraphAndGetExpThroughput(baseCombinationHeuristicResult, baseCombination, staArray, apArray, downlink, graph, linksParameters, packetSizes, txDurations, flowTimes, aggregation);
		}
		end = clock();
		double total_time_spent_heuristic = (double)(end - begin) / CLOCKS_PER_SEC;
		printCombinationWithResults(graph, baseCombination, baseCombinationHeuristicResult, baseCombinationResult, packetSizes);
		printf("Baseline Combination Heuristic Throughput: %f - Fairness: %f | Simulation Throughput: %f - Fairness: %f \n", getAggregatedResult(baseCombinationHeuristicResult, arrayLength(baseCombination)), calculateJainFairness(baseCombinationHeuristicResult,arrayLength(baseCombination)), getAggregatedResult(baseCombinationResult, arrayLength(baseCombination)), calculateJainFairness(baseCombinationResult,arrayLength(baseCombination)));
		printf("Baseline Evaluation Simulation Time: %lf\n", total_time_spent_sim);
		printf("Baseline Evaluation Heuristic Time: %lf\n", total_time_spent_heuristic);
		free(baseCombinationHeuristicResult);
		free(baseCombinationResult);
		freeArrayWithArray(baseCombination);
		free(baseCombination);
		arrayFree(flowTimes);
		free(flowTimes);
		arrayFree(txDurations);
		free(txDurations);
		arrayFree(packetSizes);
		free(packetSizes);
		freeLinkParameters(linksParameters, graph);
		freeArrayWithArray(currentPaths);
		free(currentPaths);
		freeArrayWithArray(apArray);
		free(apArray);
		listFreeWithData(stas);
		free(stas);
		listFree(aps);
		free(aps);
		if(enableExaustiveSearch){
			freeArrayWithArray(linksArray);
		} else {
			arrayFree(linksArray);
		}
		free(linksArray);
		arrayFree(staArray);
		free(staArray);
		graphFree(graph);
		free(graph);
		return(0);
	}

	double time_spent_sgraph = 0, time_spent_recalculation = 0, time_spent_partial_after = 0, time_spent_full_after = 0;
	double time_spent_w_sim_grh = 0, time_spent_w_exp_grh = 0;

	t_sgraph * summationGraph = sGraphNew(staArray, apArray, downlink, aggregation);

	t_array * previous_changed_associations = arrayNew(arrayLength(staArray));
	arrayClear(previous_changed_associations);
	t_array * new_changed_associations = arrayNew(arrayLength(staArray));
	arrayClear(new_changed_associations);

	float * partialAfterResult;
	MALLOC(partialAfterResult, sizeof(float) * arrayLength(flowTimes));
	float * partialAfterBestThroughput;
	MALLOC(partialAfterBestThroughput, sizeof(float));
	* partialAfterBestThroughput = 0;
	t_array * partialAfterBestComb;
	if(enableExaustiveSearch){
		partialAfterBestComb = arrayNew(arrayLength(staArray));
	}


	float * fullAfterResult;
	MALLOC(fullAfterResult, sizeof(float) * arrayLength(flowTimes));

	float * thresholds;
	MALLOC(thresholds, sizeof(float) * arrayLength(flowTimes));

	double time_spent_elite = 0;

	float * greedyRandomSimResult;
	MALLOC(greedyRandomSimResult, sizeof(float) * arrayLength(flowTimes));

	float * greedyRandomExpResult;
	MALLOC(greedyRandomExpResult, sizeof(float) * arrayLength(flowTimes));

	t_eliteSet * grhExpEliteSet = eliteSetNew((int) ceil(N*eliteSetSizeFactor),hashSize);

	t_array * comb = arrayNew(arrayLength(staArray));
	t_array * heuristicBestSimComb = arrayNew(arrayLength(staArray));
	float * heuristicBestSimResult;
	MALLOC(heuristicBestSimResult, sizeof(float));
	* heuristicBestSimResult = 0;
	t_array * heuristicBestExpComb = arrayNew(arrayLength(staArray));
	float * heuristicBestExpectedResult;
	MALLOC(heuristicBestExpectedResult, sizeof(float));
	* heuristicBestExpectedResult = 0;
	//float grh_exp_comparison_w_sim = 0;
	printf("Running Greedy Random Heuristic...\n");
	//clock_t begin = clock();

	t_array * baseCombination;
	baseCombination = getCurrentAssociation(currentPaths, apArray);
	float * baseCombinationExpResult;
	MALLOC(baseCombinationExpResult, sizeof(float) * arrayLength(flowTimes));
	if(baselinePrunning){
		buildSGraphAndGetExpThroughput(baseCombinationExpResult, baseCombination, staArray, apArray, downlink, graph, linksParameters, packetSizes, txDurations, flowTimes, aggregation);
	}

	float lsTimeLimit = -1;
	if (maxTimeForLS >= 0){
		lsTimeLimit = maxTimeForLS / (float) N;
	}
	if(!timeLimitedGRHExpHeuristic){
		for (int r = 0; r < N; r++) {
			t_sgraph * sGraph = sGraphNew(staArray, apArray, downlink, aggregation);

			clock_t begin = clock();
			double time_spent_after = greedyRandomizedHeuristic(greedyRandomSimResult, greedyRandomExpResult, comb, alpha, staArray, apArray, sGraph, graph, linksParameters, packetSizes, txDurations, flowTimes, verbose, r < grh_sim_N_limit ? enableAfter:0, enableLocalSearch, avoidZeroProbLink, forceAfter, lsTimeLimit, baseCombination, r == 0 ? baselineAsFirstSolution : 0, baseCombinationExpResult, baselinePrunning, probBasedPrunning, downlink, aggregation);
			clock_t end = clock();
			double total_time_spent_heuristic = (double)(end - begin) / CLOCKS_PER_SEC;


			//float grh_exp = getAggregatedResult(greedyRandomExpResult, arrayLength(comb));
			
			//printf("Result GRH-EXP: %f | ", grh_exp);
			
			//float grh_sim;
			if(enableAfter && r < grh_sim_N_limit){
				time_spent_w_sim_grh += total_time_spent_heuristic;
				fillIfBestThroughput(heuristicBestSimComb, heuristicBestSimResult, comb, greedyRandomSimResult);
				printf("N=%d GRH-SIM Best Throughput So Far: %f\n",r+1,* heuristicBestSimResult);

				//grh_sim = getAggregatedResult(greedyRandomSimResult, arrayLength(comb));
				//printf("GRH-SIM: %f | Diff: %f\n", grh_sim, (grh_sim*100 / grh_exp) - 100.0);
			}

			//printf("Times: Total: %lf | AFTER: %lf | GRH-EXP: %lf\n", total_time_spent_heuristic, time_spent_after, (total_time_spent_heuristic - time_spent_after));
			time_spent_w_exp_grh += (total_time_spent_heuristic - time_spent_after);

			if(resultPathSet && writeToFileEachNSolution){
				char str[20 + ((r+1 / 10))];
				sprintf(str, "grh_intermediate_n_%d", r+1);
				writeCombinationToFile(graph, comb, packetSizes, txDurations, flowTimes, concatString(resultPath, str));
			}

			if(eliteSetSizeFactor > 0) {
				clock_t begin = clock();
				eliteSetStore(grhExpEliteSet, comb, arrayLength(apArray), getAggregatedResult(greedyRandomExpResult, arrayLength(comb)));
				time_spent_elite += (double)(clock() - begin) / CLOCKS_PER_SEC;
			}
			fillIfBestThroughput(heuristicBestExpComb, heuristicBestExpectedResult, comb, greedyRandomExpResult);
			printf("N=%d GRH-EXP Best Throughput So Far: %f\n",r+1,* heuristicBestExpectedResult);

			if (verbose) printCombinationWithResults(graph,comb,greedyRandomExpResult,greedyRandomSimResult, packetSizes);

			printf("N=%d CID=%ld GRH-EXP=%f (Fairness=%f) GRH-SIM=%f (Fairness=%f)\n", r+1, ((unsigned long)((unsigned long) getCombinationHash(comb, arrayLength(apArray))) % grhExpEliteSet->hashStorage->hashSize), getAggregatedResult(greedyRandomExpResult, arrayLength(comb)), calculateJainFairness(greedyRandomExpResult,arrayLength(comb)), getAggregatedResult(greedyRandomSimResult, arrayLength(comb)), calculateJainFairness(greedyRandomSimResult,arrayLength(comb)));
			//if (fillIfBestThroughput(heuristicBestExpComb, heuristicBestExpectedResult, comb, greedyRandomExpResult) ){
			//	if(enableAfter) grh_exp_comparison_w_sim = grh_sim;
			//}
			sGraphFree(sGraph);
			free(sGraph);
		}
	} else if (!timeLimitedLSC) {
		int r = 0;
		while(time_spent_w_exp_grh <= time_spent_w_sim_grh) {
			t_sgraph * sGraph = sGraphNew(staArray, apArray, downlink, aggregation);

			clock_t begin = clock();
			double time_spent_after = greedyRandomizedHeuristic(greedyRandomSimResult, greedyRandomExpResult, comb, alpha, staArray, apArray, sGraph, graph, linksParameters, packetSizes, txDurations, flowTimes, verbose, r < N ? enableAfter:0, enableLocalSearch, avoidZeroProbLink, forceAfter, lsTimeLimit, baseCombination, r == 0 ? baselineAsFirstSolution : 0, baseCombinationExpResult, baselinePrunning, probBasedPrunning, downlink, aggregation);
			clock_t end = clock();
			double total_time_spent_heuristic = (double)(end - begin) / CLOCKS_PER_SEC;

			if(enableAfter && r < N){
				time_spent_w_sim_grh += total_time_spent_heuristic;
				fillIfBestThroughput(heuristicBestSimComb, heuristicBestSimResult, comb, greedyRandomSimResult);
				printf("N=%d GRH-SIM Best Throughput So Far: %f\n",r+1,* heuristicBestSimResult);
			}
			time_spent_w_exp_grh += (total_time_spent_heuristic - time_spent_after);

			fillIfBestThroughput(heuristicBestExpComb, heuristicBestExpectedResult, comb, greedyRandomExpResult);
			printf("N=%d GRH-EXP Best Throughput So Far: %f\n",r+1,* heuristicBestExpectedResult);
			sGraphFree(sGraph);
			free(sGraph);
			r++;
		}
	} else {
		int r = 0;

		float * withLocalSearchResult;
		MALLOC(withLocalSearchResult, sizeof(float) * arrayLength(flowTimes));

		float * noLocalSearchResult;
		MALLOC(noLocalSearchResult, sizeof(float) * arrayLength(flowTimes));

		t_array * bestLSComb = arrayNew(arrayLength(staArray));
		float * bestLocalSearchResult;
		MALLOC(bestLocalSearchResult, sizeof(float));
		* bestLocalSearchResult = 0;
		t_array * bestNoLSComb = arrayNew(arrayLength(staArray));
		float * bestNoLocalSearchResult;
		MALLOC(bestNoLocalSearchResult, sizeof(float));
		* bestNoLocalSearchResult = 0;
		t_array * noLSCombination = arrayNew(arrayLength(staArray));
		t_array * lSCombination = arrayNew(arrayLength(staArray));
		double time_spent_w_ls = 0;
		double time_spent_no_ls = 0;
		enableLocalSearch = 1;
		while(time_spent_no_ls <= time_spent_w_ls) {
			t_sgraph * sGraph = sGraphNew(staArray, apArray, 0, aggregation);
			double * times = alternativeGreedyRandomizedHeuristicLocalSearchComparison(withLocalSearchResult, noLocalSearchResult, noLSCombination, lSCombination, alpha, staArray, apArray, sGraph, graph, linksParameters, packetSizes, txDurations, flowTimes, verbose, r < N ? enableLocalSearch:0, avoidZeroProbLink, lsTimeLimit, baseCombinationExpResult, baselinePrunning, probBasedPrunning, downlink, aggregation);

			if(r < N){
				time_spent_w_ls += times[1];
				fillIfBestThroughput(bestLSComb, bestLocalSearchResult, lSCombination, withLocalSearchResult);
				printf("N=%d GRH-EXP-WITH-LS Best Throughput So Far: %f\n",r+1,* bestLocalSearchResult);
			}

			time_spent_no_ls += times[0];

			fillIfBestThroughput(bestNoLSComb, bestNoLocalSearchResult, noLSCombination, noLocalSearchResult);
			printf("N=%d GRH-EXP-NO-LS Best Throughput So Far: %f\n",r+1,* bestNoLocalSearchResult);
			sGraphFree(sGraph);
			free(sGraph);
			r++;
		} 

		printf("GRH-EXP-WITH-LS Best Combination:\n");
		printCombination(graph, bestLSComb, packetSizes);
		printf("GRH-EXP-NO-LS Best Combination:\n");
		printCombination(graph, bestNoLSComb, packetSizes);

		printf("GRH-EXP-WITH-LS (N=%d,Alpha=%.1f) Aggregated Throughput: %f\n", N , alpha, *bestLocalSearchResult);
		printf("GRH-EXP-WITH-LS (N=%d,Alpha=%.1f) Time: %lf\n", N, alpha, time_spent_w_ls);
		printf("GRH-EXP-NO-LS (N=%d,Alpha=%.1f) Aggregated Throughput: %f\n", N , alpha, *bestNoLocalSearchResult);
		printf("GRH-EXP-NO-LS (N=%d,Alpha=%.1f) Time: %lf\n", N, alpha, time_spent_no_ls);

		float * greedyRandomLSComparisson;
		MALLOC(greedyRandomLSComparisson, sizeof(float) * arrayLength(flowTimes));
		buildSGraphAndRunPartialAfter(greedyRandomLSComparisson, bestLSComb, staArray, apArray, graph, linksParameters, packetSizes, txDurations, flowTimes, 0, verbose, downlink, aggregation);
		printf("GRH-EXP-WITH-LS (N=%d,Alpha=%.1f) Aggregated SIM STANDALONE Throughput: %f\n", N, alpha, getAggregatedResult(greedyRandomLSComparisson, arrayLength(bestLSComb)));
		float * greedyRandomNoLSComparisson;
		MALLOC(greedyRandomNoLSComparisson, sizeof(float) * arrayLength(flowTimes));
		buildSGraphAndRunPartialAfter(greedyRandomNoLSComparisson, bestNoLSComb, staArray, apArray, graph, linksParameters, packetSizes, txDurations, flowTimes, 0, verbose, downlink, aggregation);
		printf("GRH-EXP-NO-LS (N=%d,Alpha=%.1f) Aggregated SIM STANDALONE Throughput: %f\n", N, alpha, getAggregatedResult(greedyRandomNoLSComparisson, arrayLength(bestNoLSComb)));

		return 0;
	}

	//GRH-EXP Hybrid
	if(eliteSetSizeFactor > 0) {
		eliteSetPrintValues(grhExpEliteSet);
		t_array * grh_exp_hybrid_best_comb = arrayNew(arrayLength(staArray));

		float * grh_exp_hybrid_best_result;
		MALLOC(grh_exp_hybrid_best_result, sizeof(float));
		* grh_exp_hybrid_best_result = 0;

		float * grh_exp_hybrid_elite_result;
		MALLOC(grh_exp_hybrid_elite_result, sizeof(float) * arrayLength(flowTimes));

		t_list * elite_list = grhExpEliteSet->values;
		t_eliteSetValueEntry * eliteElement;

		for (eliteElement = listBegin(elite_list); eliteElement; eliteElement = listNext(elite_list)) {
			t_array * eliteCombination = eliteElement->combination;
			//printCombination(graph,eliteCombination);
			clock_t begin = clock();
			//buildSGraphAndRunPartialAfter(grh_exp_hybrid_elite_result, eliteCombination, staArray, graph, linksParameters, packetSizes, txDurations, flowTimes, 0, verbose); //SE-AFTER
			buildSGraphAndRunPartialAfter(grh_exp_hybrid_elite_result, eliteCombination, staArray, apArray, graph, linksParameters, packetSizes, txDurations, flowTimes, 1, verbose, downlink, aggregation); //E-AFTER
			time_spent_elite += (double)(clock() - begin) / CLOCKS_PER_SEC;
			//printf("GRH-EXP-HYBRID (N=%d,Alpha=%.1f) Throughput: %f (SIM) vs %f (EXP)\n", N, alpha, getAggregatedResult(grh_exp_hybrid_elite_result, arrayLength(eliteCombination)), eliteElement->value);
			fillIfBestThroughput(grh_exp_hybrid_best_comb, grh_exp_hybrid_best_result, eliteCombination, grh_exp_hybrid_elite_result);
		}

		printf("GRH-EXP-HYBRID Best Combination:\n");
		printCombination(graph, grh_exp_hybrid_best_comb, packetSizes);
		if (resultPathSet) writeCombinationToFile(graph, grh_exp_hybrid_best_comb, packetSizes, txDurations, flowTimes, concatString(resultPath, "grh_hybrid"));
		printf("GRH-EXP-HYBRID (N=%d,Alpha=%.1f) Aggregated SIM Throughput: %f\n", N, alpha, *grh_exp_hybrid_best_result);
		printf("GRH-EXP-HYBRID (N=%d,Alpha=%.1f) Time: %lf\n", N, alpha, time_spent_elite + time_spent_w_exp_grh);
	}

	//clock_t end = clock();
	//time_spent_heuristic = (double)(end - begin) / CLOCKS_PER_SEC;
	//exit(0);

	if(enableExaustiveSearch){
		int iterationNum = 0;
		t_array * previous_combination;
		printf("Exaustive Search Algorithms...\n");
		for (combination = listBegin(allCombinations); combination; combination = listNext(allCombinations)) { 

			iterationNum++;

			if(verbose){
				printf("Trying combination %d...\n", iterationNum);
				printCombination(graph, combination, packetSizes);
			}

			int changedIndex = -1; 
			// S-Graph
			clock_t begin = clock();
			if(iterationNum == 1){
				for (int j = 0; j < arrayLength(combination); j++) {
					updateSTAAssociation(graph, summationGraph, combination, j, linksParameters, packetSizes, txDurations);
				}
			} else {
				changedIndex = checkWhichLinkHasChanged(previous_combination, combination);
				if(enableAfter){
					sGraphMarkConflictArray(previous_changed_associations, summationGraph, changedIndex);
				}
				updateSTAAssociation(graph, summationGraph, combination, changedIndex, linksParameters, packetSizes, txDurations);
			}
			clock_t end = clock();
			time_spent_sgraph += (double)(end - begin) / CLOCKS_PER_SEC;
			//printf("TIME SPENT SGRAPH: %lf\n",time_spent_sgraph);

			if(enableAfter){
				clock_t begin = clock();
				if(iterationNum == 1){
					runFullSimulation(partialAfterResult, graph, combination, packetSizes, txDurations, flowTimes, downlink); //Recalculating everything
				} else {
					sGraphMarkConflictArray(new_changed_associations, summationGraph, changedIndex); // STAMP Conflict array with new conflicts
					if (!checkEqualArray(previous_changed_associations, new_changed_associations)) {
						arraySet(previous_changed_associations, changedIndex, 0);
						runPartialSimulation(partialAfterResult, graph, combination, packetSizes, txDurations, flowTimes, previous_changed_associations, 0,  verbose, downlink); //CALL AFTER FOR PREVIOUSLY CONFLICTING SET
					}
					runPartialSimulation(partialAfterResult, graph, combination, packetSizes, txDurations, flowTimes, new_changed_associations, 0, verbose, downlink); //CALL AFTER FOR NEW CONFLICTING SET
					//if(isChangeWithinSameChannel(previous_combination, combination, changedIndex)){ // If yes, recalculate all conflicts of the channel
					//	sGraphMarkConflictArray(changed_associations, summationGraph, changedIndex); // STAMP new conflicts in Conflict array containing old conflicts 
					//	arraySet(changed_associations, changedIndex, 1); //Add changed association to the recalculation array (conflict array)
					//	runPartialSimulation(partialAfterResult, graph, combination, packetSizes, txDurations, flowTimes, changed_associations);
					//} else { //Call after two times, one for each conflict set.
					//	runPartialSimulation(partialAfterResult, graph, combination, packetSizes, txDurations, flowTimes, changed_associations); //CALL AFTER FOR PREVIOUSLY CONFLICTING SET
					//	arrayClear(changed_associations); //CLEAR CONFLICT ARRAY TO GET ONLY NEW CONFLICTS
					//	sGraphMarkConflictArray(changed_associations, summationGraph, changedIndex); // STAMP Conflict array with new conflicts
					//	arraySet(changed_associations, changedIndex, 1); //Add changed association to the recalculation array (conflict array)
					//	runPartialSimulation(partialAfterResult, graph, combination, packetSizes, txDurations, flowTimes, changed_associations); //CALL AFTER FOR NEW CONFLICTING SET
					//}
				}
				arrayClear(previous_changed_associations);
				arrayClear(new_changed_associations);
				end = clock();
				time_spent_partial_after += (double)(end - begin) / CLOCKS_PER_SEC;
			}

			begin = clock();
			t_array * paths = buildPaths(combination);
			disableLinksInDifferentChannels(graph, combination);
			calculateUpperThresholds(thresholds, graph, paths, txDurations, packetSizes);
			freeArrayWithArray(paths);
			free(paths);
			graphReenableAll(graph);
			end = clock();
			time_spent_recalculation += (double)(end - begin) / CLOCKS_PER_SEC;

			//FULL AFTER SIMULATION
			if(enableAfter && enableAfterFull){
				printf("Full Simulation:\n");
				clock_t begin = clock();
				runFullSimulation(fullAfterResult, graph, combination, packetSizes, txDurations, flowTimes, downlink);
				clock_t end = clock();
				time_spent_full_after += (double)(end - begin) / CLOCKS_PER_SEC;
			}

			float aggPartialExp = 0, aggFullExp = 0, aggPartialSim = 0, aggFullSim = 0;
			//PRINT RESULTS;
			for (int f = 0; f < arrayLength(flowTimes); f++) {
				clock_t begin = clock();
				//float partialExp = sGraphGetSTAExpectedThroughput(summationGraph, f, linksParameters);
				float partialExp = getExpectedThroughputLimitedByGenerationRate(f, packetSizes, txDurations, flowTimes, summationGraph, graph, linksParameters);
				clock_t end = clock();
				time_spent_sgraph += (double)(end - begin) / CLOCKS_PER_SEC;
				aggPartialExp += partialExp;
				aggFullExp += thresholds[f];
				if(enableAfter) aggPartialSim += partialAfterResult[f];
				if(enableAfter && enableAfterFull) aggFullSim += fullAfterResult[f];
				if(verbose){
					if(enableAfter){
						printf("Flow %d Result - P-Exp: %f | Full-Exp: %f | P-Sim: %f | Full-Sim: %f\n",f, partialExp, thresholds[f], partialAfterResult[f], enableAfterFull ? fullAfterResult[f] : 0.0);
					} else {
						printf("Flow %d Result - P-Exp: %f | Full-Exp: %f \n",f, partialExp, thresholds[f]);
					}
				}
			}
			if(verbose) printf("Aggreg. Result - P-Exp: %f | Full-Exp: %f | P-Sim: %f | Full-Sim: %f\n", aggPartialExp, aggFullExp, aggPartialSim, aggFullSim);
			
			fillIfBestThroughput(partialAfterBestComb, partialAfterBestThroughput, combination, partialAfterResult);

			previous_combination = combination;

			//float combinationThreshold = 0;
			//for (int z = 0; z < arrayLength(flowTimes); z++) {
			//	combinationThreshold += thresholds[z];
			//	float expT = sGraphGetSTAExpectedThroughput(summationGraph, z, linksParameters);
			//	printf("OLD Threshold function %d - %f vs. NEW: %f\n", z, thresholds[z], expT);
			//}

			//exit(0);
			//if(enableAfter){
			////if(combinationThreshold > bestThroughput){
			//	//graphPrint(graph);
			//	//exit(0);
			//	begin = clock();
			//	r = simulationSimulate(graph, paths, flowTimes, txDurations);
			//	end = clock();
			//	time_spent_after += (double)(end - begin) / CLOCKS_PER_SEC;
			//	//printf("TIME SPENT AFTER: %lf\n",time_spent_after);
	//
			//	float aggregatedThroughput = 0;
			//	for (j = 0; j < i; j++) {
			//		double rate = ((int) arrayGet(packetSizes, j)) / (r->meanIntervalPerFlow[j] * ((int) arrayGet(txDurations, j))) * GRAPH_MULTIPLIER; // Packet Size / (interval * txDuration) * MULTIPLICATION FACTOR
			//		//float threshold = ((int) upThresholds[j])/1000000.0;
			//		printf("Flow %d - Cost: %f | Upper Threshold: %f\n", j, rate, thresholds[j]);
			//		//if(rate > threshold){
			//		//	threshold_violations++;
			//		//	printf("Cost above threshold! Violations: %d\n", threshold_violations);
			//			//exit(-1);
			//		//}
			//		aggregatedThroughput += rate;
			//	}
	//
			//	printf("Combination Aggregated Cost: %f , Aggregated Threshold: %f\n", aggregatedThroughput, combinationThreshold);
			//	
			//	if (aggregatedThroughput > combinationThreshold){
			//		printf("Total Cost above threshold! Violations: %d\n", threshold_violations);
			//		//exit(-1);
			//		threshold_violations++;
			//	}
	//
			//	if(aggregatedThroughput > bestThroughput){
			//		bestThroughput = aggregatedThroughput;
			//		bestCombination = combination;
			//		for (j = 0; j < i; j++) {
			//			bestFlows[j] = ((int) arrayGet(packetSizes, j)) / (r->meanIntervalPerFlow[j] * ((int) arrayGet(txDurations, j))) * GRAPH_MULTIPLIER;
			//		}
			//	}
			//	//exit(0);
	//
			//	freeReturn(r);
			//	free(r);
			////} else {
			////	prunnedCombinations++;
			////	printf("Combination Prunned! Thresh: %f vs Best: %f - Total prunned: %d\n", combinationThreshold, bestThroughput, prunnedCombinations);
			////}
			//}
	//
			//previous_combination = combination;
			//
			//freeArrayWithArray(paths);
			//free(paths);
			//graphReenableAll(graph);
			////printf("Restored Graph:");
			////graphPrint(graph);
			////exit(0);
		}
	}

	float aggBaselineSimResult = 0;
	float aggBaselineExpResult = 0;
	//t_array * baseCombination;
	if (!skipBaseline || considerBaselineAsSolution){
		if (considerBaselineAsSolution){
			printf("CONSIDERING baseline\n");
		}
		//baseCombination = getCurrentAssociation(currentPaths, apArray);
		float * baseCombinationResult;
		MALLOC(baseCombinationResult, sizeof(float) * arrayLength(flowTimes));
		if(forceAfter){
			buildSGraphAndRunPartialAfter(baseCombinationResult, baseCombination, staArray, apArray, graph, linksParameters, packetSizes, txDurations, flowTimes, 0, verbose, downlink, aggregation);
		} else {
			buildSGraphAndRunPartialAfter(baseCombinationResult, baseCombination, staArray, apArray, graph, linksParameters, packetSizes, txDurations, flowTimes, 1, verbose, downlink, aggregation);
		}
		aggBaselineSimResult = getAggregatedResult(baseCombinationResult, arrayLength(baseCombination));
		float * baseCombinationHeuristicResult;
		MALLOC(baseCombinationHeuristicResult, sizeof(float) * arrayLength(flowTimes));
		buildSGraphAndGetExpThroughput(baseCombinationHeuristicResult, baseCombination, staArray, apArray, downlink, graph, linksParameters, packetSizes, txDurations, flowTimes, aggregation);
		aggBaselineExpResult = getAggregatedResult(baseCombinationHeuristicResult, arrayLength(baseCombination));
		printf("Baseline Combination Heuristic Throughput: %f - Fairness: %f | Simulation Throughput: %f - Fairness: %f \n", aggBaselineExpResult, calculateJainFairness(baseCombinationHeuristicResult,arrayLength(baseCombination)), aggBaselineSimResult, calculateJainFairness(baseCombinationResult,arrayLength(baseCombination)));
		free(baseCombinationResult);
		free(baseCombinationHeuristicResult);
	}
	
	if(enableAfter){
		printf("GRH-SIM Best Combination:\n");
		//printf("GRH-SIM Tput Best=%f vs Tput Baseline=%f\n", *heuristicBestSimResult, aggBaselineSimResult);
		if (considerBaselineAsSolution && aggBaselineSimResult > *heuristicBestSimResult){
			printCombination(graph, baseCombination, packetSizes);
			if (resultPathSet) writeCombinationToFile(graph, baseCombination, packetSizes, txDurations, flowTimes, concatString(resultPath, "grh_sim"));
			printf("Best of GRH-SIM is the baseline\n");
			printf("GRH-SIM (N=%d,Alpha=%.1f) Aggregated Throughput: %f\n", (grh_sim_N_limit < 0) ? N : grh_sim_N_limit, alpha, aggBaselineSimResult);
		} else {
			printCombination(graph, heuristicBestSimComb, packetSizes);
			if (resultPathSet) writeCombinationToFile(graph, heuristicBestSimComb, packetSizes, txDurations, flowTimes, concatString(resultPath, "grh_sim"));
			printf("GRH-SIM (N=%d,Alpha=%.1f) Aggregated Throughput: %f\n", (grh_sim_N_limit < 0) ? N : grh_sim_N_limit, alpha, *heuristicBestSimResult);
		}
		
	}

	printf("GRH-EXP Best Combination:\n");
	//printf("GRH-EXP Tput Best=%f vs Tput Baseline=%f\n", *heuristicBestExpectedResult, aggBaselineExpResult);
	if (considerBaselineAsSolution && aggBaselineExpResult > *heuristicBestExpectedResult){
		printCombination(graph, baseCombination, packetSizes);
		if (resultPathSet) writeCombinationToFile(graph, baseCombination, packetSizes, txDurations, flowTimes, concatString(resultPath, "grh_exp"));
		printf("Best of GRH-EXP is the baseline\n");
		printf("GRH-EXP (N=%d,Alpha=%.1f) Aggregated EXP Throughput: %f\n", N, alpha, aggBaselineExpResult);
	} else {
		printCombination(graph, heuristicBestExpComb, packetSizes);
		if (resultPathSet) writeCombinationToFile(graph, heuristicBestExpComb, packetSizes, txDurations, flowTimes, concatString(resultPath, "grh_exp"));
		printf("GRH-EXP (N=%d,Alpha=%.1f) Aggregated EXP Throughput: %f\n", N, alpha, *heuristicBestExpectedResult);
	}
	//if(enableAfter) printf("GRH-EXP (N=%d,Alpha=%.1f) Aggregated SIM Throughput: %f\n", N, alpha, grh_exp_comparison_w_sim);

	if (!skipStandalone){
		float * greedyRandomExpSimComparisson;
		MALLOC(greedyRandomExpSimComparisson, sizeof(float) * arrayLength(flowTimes));
		buildSGraphAndRunPartialAfter(greedyRandomExpSimComparisson, heuristicBestExpComb, staArray, apArray, graph, linksParameters, packetSizes, txDurations, flowTimes, 0, verbose, downlink, aggregation);
		printf("GRH-EXP (N=%d,Alpha=%.1f) Aggregated SIM STANDALONE Throughput: %f\n", N, alpha, getAggregatedResult(greedyRandomExpSimComparisson, arrayLength(comb)));
	}

	if(enableAfter && enableExaustiveSearch){
		printf("E-SIM Best Combination:\n");
		printCombination(graph, partialAfterBestComb, packetSizes);
		printf("E-SIM (Partitioned) Aggregated Throughput: %f\n", *partialAfterBestThroughput);
	}

	if(enableAfter){
		printf("Difference(%%) GRH-SIM GRH-EXP: %f\n", ((*heuristicBestSimResult * 100.0) / (float) *heuristicBestExpectedResult) - 100.0);
		if(enableExaustiveSearch){
			printf("Difference(%%) GRH-SIM E-SIM: %f\n", ((*partialAfterBestThroughput * 100.0) / (float) *heuristicBestSimResult) - 100.0);
			printf("Difference(%%) GRH-EXP E-SIM: %f\n", ((*partialAfterBestThroughput * 100.0) / (float) *heuristicBestExpectedResult) - 100.0);
		}
	}

	if(enableAfter) printf("GRH-SIM (N=%d,Alpha=%.1f) Time: %lf\n", (grh_sim_N_limit < 0) ? N : grh_sim_N_limit, alpha, time_spent_w_sim_grh);
	printf("GRH-EXP (N=%d,Alpha=%.1f) Time: %lf\n", N, alpha, time_spent_w_exp_grh);
	if(enableExaustiveSearch){
		printf("E-EXP (Partitioned) Time: %lf\n",time_spent_sgraph);
		printf("E-EXP (Full) Time: %lf\n",time_spent_recalculation);
		if(enableAfter){
			printf("E-SIM (Partitioned) Time: %lf\n",time_spent_partial_after);
			if(enableAfterFull) printf("E-SIM (Full) Time: %lf\n",time_spent_full_after);
		}
	}
	//if (enableAfter) {
	//	printf("Best combination:\n");
	//	printCombination(graph, bestCombination);
	//	printf("Best intervals:\n");
	//	for (j = 0; j < i; j++) {
	//		printf("Flow %d cost: %.2f\n", j, bestFlows[j]);
	//	}
	//	printf("Best aggregated throughput: %f\n", bestThroughput);
	//}

	/*
	r = simulationSimulate(graph, currentPaths, flowTimes, txDurations);


	for (j = 0; j < i; j++) {
		printf("Flow %d cost: %.2f\n", j, r->meanIntervalPerFlow[j]);
	}
	//printf("%.2f\n", currentCost / GRAPH_MULTIPLIER);
	return(0);
	*/

	getrusage(RUSAGE_SELF, & usage);
	printf("Done in %.6f\n", usage.ru_utime.tv_sec + usage.ru_utime.tv_usec / 1.0e6); // User CPU time usage

	free(partialAfterBestThroughput);
	free(heuristicBestSimResult);
	free(heuristicBestExpectedResult);
	free(partialAfterResult);
	free(greedyRandomExpResult);
	free(greedyRandomSimResult);
	free(thresholds);
	free(fullAfterResult);
	free(baseCombinationExpResult);

	eliteSetFree(grhExpEliteSet);
	free(grhExpEliteSet);

	freeArrayWithArray(apArray);
	//arrayFree(apArray);
	free(apArray);

	listFreeWithData(stas);
	free(stas);
	listFree(aps);
	free(aps);
	//free(bestFlows);

	//freeArrayWithArray(heuristicBestSimComb);
	//free(heuristicBestSimComb);

	freeArrayWithArray(baseCombination);
	free(baseCombination);

	freeArrayWithArray(comb);
	free(comb);

	if(enableExaustiveSearch){
		for (combination = listBegin(allCombinations); combination; combination = listNext(allCombinations)) {
			arrayFree(combination);
		}
	//free(combination);
	
		listFreeWithData(allCombinations);
		free(allCombinations);

		//freeArrayWithArray(partialAfterBestComb);
		//free(partialAfterBestComb);
	}
	
	arrayFree(staArray);
	free(staArray);

	if(enableExaustiveSearch){
		freeArrayWithArray(linksArray);
	} else {
		arrayFree(linksArray);
	}
	free(linksArray);

	arrayFree(flowTimes);
	free(flowTimes);
	arrayFree(txDurations);
	free(txDurations);
	freeArrayWithArray(currentPaths);
	free(currentPaths);
	freeLinkParameters(linksParameters, graph);
	graphFree(graph);
	free(graph);
	sGraphFree(summationGraph);
	free(summationGraph);

	arrayFree(packetSizes);
	free(packetSizes);
	arrayFree(new_changed_associations);
	free(new_changed_associations);
	arrayFree(previous_changed_associations);
	free(previous_changed_associations);

	return(0);
}

