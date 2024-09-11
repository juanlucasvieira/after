#define _ISOC99_SOURCE
#include <math.h>
#include <string.h>

//#include <sys/times.h>

#include "simulationh2.h"
#include "memory.h"
#include "list.h"
#include "graph.h"
#include "array.h"
#include "stack.h"
#include "stateh2.h"
#include "errormodel.h"
#include "quickSort.h"

//#include <time.h>
//#include <sys/resource.h>


//#define NOISE -93.966
//#define CHUNKSIZE 8000
//#define RX_SENSITIVITY -100.00

typedef struct {

	t_list * packets;
	t_array * individualFlowCounts;
} t_local_queue;

typedef struct {
	t_local_queue * localQueue;
	t_list * activeNodes;
	int numberOfNodes;
	int queueLimit;
} t_queues;

typedef struct {
	int id;
	int flow;
	t_weight initialTime;
	int currentHop;
	t_weight ETA;
	int lastIteration;
	int retries;
	int maxRetries;
	double deliveryProbability;
	t_weight waitingSince;
} t_packet;

typedef struct {
	int ongoing;
	int destination;
	t_weight startTime;
	int txTime;
	double successRate;
	int packetSize;
	t_weight lastTimeChunkWasCalculated;
} t_transmission;

typedef struct {
	t_list * nodes;
} t_transmitters;

int simulationConflictNodeIndex(int * linkIndexBase, int pathIndex, int linkIndex) {

	return(linkIndexBase[pathIndex] + linkIndex);
}

t_queues * queuesNew(int numberOfNodes, int queueLimit) {

	t_queues * queues;

	MALLOC(queues, sizeof(t_queues));
	MALLOC(queues->localQueue, numberOfNodes * sizeof(t_local_queue));
	memset(queues->localQueue, 0, numberOfNodes * sizeof(t_local_queue));

	queues->activeNodes = listNew();

	queues->numberOfNodes = numberOfNodes;
	queues->queueLimit = queueLimit;

	return(queues);
}

void queuesAddNode(t_queues * queues, unsigned long node, unsigned long nflows) {

	if (queues->localQueue[node].packets) return;

	queues->localQueue[node].packets = listNew();
	queues->localQueue[node].individualFlowCounts = arrayNew(nflows);
	arrayClear(queues->localQueue[node].individualFlowCounts);

	/*
	 * Avoid 0, as it would be confusing with NULL (end of list).
	 */
	listAdd(queues->activeNodes, (void *) (node + 1));
}

t_list * queuesActiveNodes(t_queues * queues) {

	return(queues->activeNodes);
}

void queuesAddPaths(t_queues * queues, t_array * paths) {

	int numberOfPaths, numberOfNodes;
	int i, j;
	t_array * path;

	numberOfPaths = arrayLength(paths);

	for (i = 0; i < numberOfPaths; i++) {

		path = arrayGet(paths, i);
		numberOfNodes = arrayLength(path) - 1;

		for (j = 0; j < numberOfNodes; j++) {

			queuesAddNode(queues, (unsigned long) arrayGet(path, j), numberOfPaths);
		}
	}
}

double getLinkSuccessProb(t_graph * graph, int src, int dst){
	return getLinkSuccessProbability(graph, CHUNKSIZE, src, dst);
}

double getLinkSignal(t_graph * graph, int src, int dst){
	return graphGetCost(graph, src, dst) / (double) GRAPH_MULTIPLIER;
}

double dbmToW(double dbmValue){
	return (pow (10.0, (dbmValue) / 10.0)) / (double) 1000;
}

double wToDBm(double wattsValue){
	return (double) 10 * log10((((double) 1000) * wattsValue));
}

double getLinkSignalInWatts(t_graph * graph, int src, int dst){
	double signal = graphGetCost(graph, src, dst) / (double) GRAPH_MULTIPLIER;
	double signalDBM = dbmToW(signal);
	return signalDBM;
}



//Recalculating this everytime might be SLOW! Storing the calculated values can improve performance.
double getLinkSuccessProbability(t_graph * graph, int packetsize, int src, int dst){
#ifdef USE_SIGNAL_METRIC
	double signal = graphGetCost(graph, src, dst) / (double) GRAPH_MULTIPLIER;
	double snrDB = signal - NOISE;
	double linearSNR =  pow (10.0, (snrDB) / 10.0);
	//double successRate = GetSuccessRate(linearSNR, packetsize, ErpOfdmRate54Mbps);
	double successRate = GetSuccessRate(linearSNR, packetsize, HtMcs6_20mhz);
	if (successRate < 0 || successRate > 1) {
		printf("Error! Success Rate has a invalid value: %f (Params: Signal=%f, ChunkSize=%d, Src=%d, Dst=%d)\n", successRate, signal, packetsize, src, dst);
		exit(1);
	}
	return successRate;
#else
	return (double) GRAPH_MULTIPLIER / (double) graphGetCost(graph, src, dst);
#endif
}

double getLinkSuccessProbabilityWithInterference(t_graph * graph, double noisePlusInterference, int packetsize, int src, int dst, int mode){
#ifdef USE_SIGNAL_METRIC
	double signal = graphGetCost(graph, src, dst) / (double) GRAPH_MULTIPLIER;
	//printf("Signal=%f\n", signal);
	//printf("Signal Contrary=%f\n", (graphGetCost(graph, dst, src) / (double) GRAPH_MULTIPLIER));
	double snirDB = signal - noisePlusInterference;
	double linearSNR =  pow (10.0, (snirDB) / 10.0);
	//double successRate = GetSuccessRate(linearSNR, packetsize, ErpOfdmRate54Mbps);
	double successRate = GetSuccessRate(linearSNR, packetsize, HtMcs6_20mhz);
	if (successRate < 0 || successRate > 1) {
		printf("Error! Success Rate has a invalid value: %f (Params: Signal=%f, ChunkSize=%d, Src=%d, Dst=%d)\n", successRate, signal, packetsize, src, dst);
		exit(1);
	}
	return successRate;
#else
	return (double) GRAPH_MULTIPLIER / (double) graphGetCost(graph, src, dst);
#endif
}

void queuesFree(t_queues * queues) {

	unsigned long i;

	for (i = (unsigned long) listBegin(queues->activeNodes);
		i; i = (unsigned long) listNext(queues->activeNodes)) {

		listFreeWithData(queues->localQueue[i-1].packets);
		free(queues->localQueue[i-1].packets);
		arrayFree(queues->localQueue[i-1].individualFlowCounts);
		free(queues->localQueue[i-1].individualFlowCounts);
	}
	free(queues->localQueue);
	listFree(queues->activeNodes);
	free(queues->activeNodes);
}

int queuesSize(t_queues * queues, int node) {

	return(listLength(queues->localQueue[node].packets));
}

t_packet * queuesFirst(t_queues * queues, int node) {

	return(listBegin(queues->localQueue[node].packets));
}

void queuesAddPacket(t_queues * queues, t_packet * packet, int node) {

	t_packet * last;

	//printf("Queue Size: %ld\n",(unsigned long) arrayGet(queues->localQueue[node].individualFlowCounts, packet->flow));

//#ifdef OLD
	if ((unsigned long) arrayGet(queues->localQueue[node].individualFlowCounts, packet->flow) == queues->queueLimit) {

		for (last = listEnd(queues->localQueue[node].packets); last; last = listPrev(queues->localQueue[node].packets)) {

			if (last->flow == packet->flow) {
//printf("Discarding packet from flow %d at node %d due to overflow (Size=%d | Limit=%d)\n", last->flow, node, queuesSize(queues, node), queues->queueLimit);
				listDelCurrent(queues->localQueue[node].packets);
				free(last);
				break ;
			}
		}

//		listDelLastWithData(queues->packets[node]);
	}
	else {

		arrayInc(queues->localQueue[node].individualFlowCounts, packet->flow);
	}
//#endif
#ifdef DROPTAIL
	if (listLength(queues->localQueue[node].packets) == queues->queueLimit) {

		last = listEnd(queues->localQueue[node].packets);
		listDelCurrent(queues->localQueue[node].packets);
		free(last);
	}
#endif
	listAdd(queues->localQueue[node].packets, packet);
}

void queuesDelPacket(t_queues * queues, t_packet * packet, int node) {

	arrayDec(queues->localQueue[node].individualFlowCounts, packet->flow);
	listDel(queues->localQueue[node].packets, packet);
}

t_list * queuesNodeQueue(t_queues * queues, int node) {

	return(queues->localQueue[node].packets);
}

t_graph * simulationConflictGraph(t_graph * graph, t_array * paths, int * linkIndexBase) {

	t_graph * conflict;
	t_array * path1, * path2;
	int numberOfLinks;
	int i, j, k, l;
	long head1, head2;
#ifndef USE_INTERFERENCE
	long tail1, tail2;
#endif

	numberOfLinks = 0;
	for (i = 0; i < arrayLength(paths); i++) {

		path1 = arrayGet(paths, i);
		linkIndexBase[i] = numberOfLinks;
		numberOfLinks += (arrayLength(path1) - 1);
	}

	conflict = graphNew(numberOfLinks);

	for (i = 0; i < arrayLength(paths); i++) {

		path1 = arrayGet(paths, i);
		for (j = 0; j < arrayLength(path1) - 1; j++) {

			head1 = (long) arrayGet(path1, j);
#ifndef USE_INTERFERENCE
			tail1 = (long) arrayGet(path1, j+1);
#endif
			for (k = i; k < arrayLength(paths); k++) {

				path2 = arrayGet(paths, k);
				for (l = (k == i) ? j : 0; l < arrayLength(path2) - 1; l++) {

					head2 = (long) arrayGet(path2, l);
#ifndef USE_INTERFERENCE
					tail2 = (long) arrayGet(path2, l+1);
#endif
					//printf("H1:%ld T1:%ld H2:%ld T2:%ld\n", head1, tail1, head2, tail2);
					//printf("%ld -> %ld\n%ld -> %ld\n", head1, tail1, head2, tail2);
					if (graphCheckLinkConflict(graph, head1, head2)) {
						//printf("%ld <-> %ld CONFLICTS!!!\n", head1, head2);
						graphAddLink(conflict, 
							simulationConflictNodeIndex(linkIndexBase, i, j),
							simulationConflictNodeIndex(linkIndexBase, k, l),
							1);
						graphAddLink(conflict, 
							simulationConflictNodeIndex(linkIndexBase, k, l),
							simulationConflictNodeIndex(linkIndexBase, i, j),
							1);
					}
					else if (graphCheckLinkConflict(graph, head2, head1)) {
						//printf("%ld <-> %ld CONFLICTS!!!\n", head2, head1);
						graphAddLink(conflict, 
							simulationConflictNodeIndex(linkIndexBase, i, j),
							simulationConflictNodeIndex(linkIndexBase, k, l),
							1);
						graphAddLink(conflict, 
							simulationConflictNodeIndex(linkIndexBase, k, l),
							simulationConflictNodeIndex(linkIndexBase, i, j),
							1);
					}
#ifndef USE_INTERFERENCE
					else if (graphCheckLinkConflict(graph, head2, tail1)) {
						//printf("%ld <-> %ld CONFLICTS!!!\n", head2, tail1);
						graphAddLink(conflict, 
							simulationConflictNodeIndex(linkIndexBase, i, j),
							simulationConflictNodeIndex(linkIndexBase, k, l),
							1);
						graphAddLink(conflict, 
							simulationConflictNodeIndex(linkIndexBase, k, l),
							simulationConflictNodeIndex(linkIndexBase, i, j),
							1);
					}
					else if (graphCheckLinkConflict(graph, head1, tail2)) {
						//printf("%ld <-> %ld CONFLICTS!!!\n", head1, tail2);
						graphAddLink(conflict, 
							simulationConflictNodeIndex(linkIndexBase, i, j),
							simulationConflictNodeIndex(linkIndexBase, k, l),
							1);
						graphAddLink(conflict, 
							simulationConflictNodeIndex(linkIndexBase, k, l),
							simulationConflictNodeIndex(linkIndexBase, i, j),
							1);
					}
#endif
				}
			}
		}
	}

//printf("Conflict graph:\n\n");
//graphPrint(conflict);
	return(conflict);
}

//#define STATE_HASH_SIZE		1024
#define STATE_HASH_SIZE		(1 << 24)
//#define STATE_HASH_SIZE		8388608

void printPaths(t_array * paths) {

	t_array * path;
	int i, j;

	printf("Simulating with %d paths:\n", arrayLength(paths));
	for (i = 0; i < arrayLength(paths); i++) {

		path = arrayGet(paths, i);
		for (j = 0; j < arrayLength(path) - 1; j++) {
	
			printf("%ld -> ", (long) arrayGet(path, j));
		}
		printf("%ld\n", (long) arrayGet(path, j));
	}
}

int getFlowByNode(t_array * paths, int node){
	for (int f = 0; f < arrayLength(paths); f++){
		int a = (long) arrayGet(arrayGet(paths, f), 0);
		int b = (long) arrayGet(arrayGet(paths, f), 1);
		if(node == a || node == b) return f;
	}
	return -1;
}

/*
int calculateNumberOfBitsTransmitted(int initialTime, int currentTime, int packetSize, int packetTxTime){
	double txTimeInSeconds = packetTxTime / (double) 1000000; //Convert Packet Tx Time from microsecond to second
	double simTime = (double) txTimeInSeconds / GRAPH_MULTIPLIER; //Get SimTime
	double txTimeInSimTime = txTimeInSeconds / simTime; //Convert Packet Tx Time from second to simulation time
	int elapsed = currentTime - initialTime;
	printf("txTimeInSeconds=%.10f simTime=%.10f txTimeInSimTime=%.2f elapsed=%d\n", txTimeInSeconds, simTime, txTimeInSimTime, elapsed);
	int chunkSize = (elapsed / txTimeInSimTime) * packetSize;
	if (chunkSize > packetSize){
		printf("Error! Calculated chunk size is greater than packet size! (Chunk=%d vs Packet=%d)\n", chunkSize, packetSize);
		exit(1);
	}
	return chunkSize;
}
*/

int calculateNumberOfBitsTransmitted(int initialTime, int currentTime, int packetSize, int packetTxTime){
	int elapsed = currentTime - initialTime;
	int chunkSize = (elapsed / (double) packetTxTime) * packetSize;
	//printf("chunkSize=%d txTimeInSimTime=%d elapsed=%d\n", chunkSize, packetTxTime, elapsed);
	//if(elapsed != packetTxTime){
	//	exit(1);
	//}
	if (chunkSize > packetSize){
		printf("Error! Calculated chunk size is greater than packet size! (Chunk=%d vs Packet=%d)\n", chunkSize, packetSize);
		exit(1);
	}
	return chunkSize;
}

void increasePowerRxAtNode(t_graph * graph, int transmitter, int receiver, double * powerRXByNode){
	//printf("Power RX Increased at Node %d by %lf * 10^-10 (%lf * 10^-10 -> %lf * 10^-10)\n", receiver , getLinkSignalInWatts(graph, transmitter, receiver) * 10000000000 , powerRXByNode[receiver] * 10000000000, (powerRXByNode[receiver] + getLinkSignalInWatts(graph, transmitter, receiver)) * 10000000000);
	powerRXByNode[receiver] += getLinkSignalInWatts(graph, transmitter, receiver);
}

void decreasePowerRxAtNode(t_graph * graph, int transmitter, int receiver, double * powerRXByNode){
	//printf("Power RX Decreased at Node %d by %lf * 10^-10 (%lf * 10^-10 -> %lf * 10^-10)\n", receiver , getLinkSignalInWatts(graph, transmitter, receiver) * 10000000000,  powerRXByNode[receiver] * 10000000000, (powerRXByNode[receiver] - getLinkSignalInWatts(graph, transmitter, receiver)) * 10000000000);
	powerRXByNode[receiver] -= getLinkSignalInWatts(graph, transmitter, receiver);
}

void updateAffectedTransmissions(t_graph * graph, t_transmission * transmissions, t_list * nodesTransmittingToThisDst, double * powerInNode, int destination, t_weight time){
	for (int transmitter = (long) listBegin(nodesTransmittingToThisDst); transmitter; transmitter = (long) listNext(nodesTransmittingToThisDst)) {
		int transmitterId = transmitter - 1;
		int isOngoing = transmissions[transmitterId].ongoing;
		if(isOngoing){
			if(time - transmissions[transmitterId].lastTimeChunkWasCalculated > 0){
				int chunkSize = calculateNumberOfBitsTransmitted(transmissions[transmitterId].lastTimeChunkWasCalculated, time, transmissions[transmitterId].packetSize, transmissions[transmitterId].txTime);
				double noisePlusInterference = powerInNode[destination] - getLinkSignalInWatts(graph, transmitterId, destination);
				double noisePlusInterferenceIndBm = wToDBm(noisePlusInterference);
				double chunkSuccessRate = getLinkSuccessProbabilityWithInterference(graph, noisePlusInterferenceIndBm, chunkSize, transmitterId, destination, ErpOfdmRate54Mbps);
				//printf("Chunk - Interval=[%ld,%ld] Size=%d Chunk Success Rate=%f\n", transmissions[transmitterId].lastTimeChunkWasCalculated, time, chunkSize, chunkSuccessRate);
				//printf("Updating transmission of Node %d - Interference(W)=%lf * 10^-10 PSR:%lf->%lf\n", transmitterId, noisePlusInterference * 10000000000, transmissions[transmitterId].successRate, transmissions[transmitterId].successRate * chunkSuccessRate);
				transmissions[transmitterId].successRate *= chunkSuccessRate;
				transmissions[transmitterId].lastTimeChunkWasCalculated = time;
			}
		}
	}
}

//void setTransmissionStart(t_graph * graph, int transmitter, int receiver, int flowNumber, t_array * txTimes, t_array * isNodeAReceiver, t_transmission * nodesTransmissions, t_transmitters * transmitterNodes, double * powerRXByNode, int time){
void setTransmissionStart(t_graph * graph, int transmitter, int receiver, int flowNumber, int timeToTransmit, t_array * isNodeAReceiver, t_transmission * nodesTransmissions, t_transmitters * transmitterNodes, double * powerRXByNode, int time){
	//printf("Transmission Start %d -> %d at time %d\n",transmitter,receiver,time);
	nodesTransmissions[transmitter].ongoing = 1;
	nodesTransmissions[transmitter].destination = receiver;
	//nodesTransmissions[transmitter].txTime = (long) arrayGet(txTimes, flowNumber);
	nodesTransmissions[transmitter].txTime = timeToTransmit;
	nodesTransmissions[transmitter].successRate = 1;
	nodesTransmissions[transmitter].lastTimeChunkWasCalculated = time;
	nodesTransmissions[transmitter].startTime = time;
	nodesTransmissions[transmitter].packetSize = CHUNKSIZE;

	t_list * neighbors = graphGetNeighbors(graph, transmitter); 
	int * neibor;
	for (neibor = listBegin(neighbors); neibor; neibor = listNext(neighbors)) {
		if((long) arrayGet(isNodeAReceiver, * neibor) && getLinkSignal(graph, transmitter, * neibor) > RX_SENSITIVITY){
			//UPDATE INTERFERENCE IN ALL NODES THAT TRANSMIT TO THE NEIGHBOR
			updateAffectedTransmissions(graph, nodesTransmissions, transmitterNodes[* neibor].nodes, powerRXByNode, * neibor, time);
			increasePowerRxAtNode(graph, transmitter, * neibor, powerRXByNode);
		}
	}

	//arraySet(isNodeAReceiver, receiver, 1);

	t_list * nodesTransmittingToDst = transmitterNodes[receiver].nodes;
	listAdd(nodesTransmittingToDst, (void *) (long) (transmitter + 1));
	//increasePowerRxAtNode(graph, transmitter, receiver, powerRXByNode);
}

void setTransmissionEnd(t_graph * graph, int transmitter, int receiver, int flowNumber, t_array * flowTimes, t_array * isNodeAReceiver, t_transmission * nodesTransmissions, t_transmitters * transmitterNodes, double * powerRXByNode, int time){
	//printf("Transmission End %d -> %d at time %d\n",transmitter,receiver,time);
	t_list * neighbors = graphGetNeighbors(graph, transmitter); 
	int * neibor;
	for (neibor = listBegin(neighbors); neibor; neibor = listNext(neighbors)) {
		if((long) arrayGet(isNodeAReceiver, * neibor) && getLinkSignal(graph, transmitter, * neibor) > RX_SENSITIVITY){
			//UPDATE INTERFERENCE IN ALL NODES THAT TRANSMIT TO THE NEIGHBOR
			updateAffectedTransmissions(graph, nodesTransmissions, transmitterNodes[* neibor].nodes, powerRXByNode, * neibor, time);
			decreasePowerRxAtNode(graph, transmitter, * neibor, powerRXByNode);
		}
	}

	//arraySet(isNodeAReceiver, receiver, 0);
	nodesTransmissions[transmitter].ongoing = 0;
	t_list * nodesTransmittingToDst = transmitterNodes[receiver].nodes;
	listDel(nodesTransmittingToDst, (void *) (long) (transmitter + 1));
	//exit(0);
}

float * getCollisionProbability(t_graph * graph, t_array * paths, t_array * airtimes, t_array * nodeTransmittingSince, t_array * nodeBusySince, t_array * busytimes, long totalTime){
	float * collisionProbabilities;
	MALLOC(collisionProbabilities, sizeof(float) * arrayLength(paths));

	/*
	for (int n = 0; n < arrayLength(airtimes); n++){
		long at = ((long) arrayGet(airtimes, n));
		long id = ((long) arrayGet(idletimes, n));
		if (at > 0 || id > 0) printf("N%d=%ld,%ld\n",n,at,id);
	}
	*/

	t_array * auxNeighbA = arrayNew(graphSize(graph));
	for (int f = 0; f < arrayLength(paths); f++){
		int a = (long) arrayGet(arrayGet(paths, f), 0);
		int b = (long) arrayGet(arrayGet(paths, f), 1);     
		t_list * neighborsA = graphGetNeighbors(graph, a);   
		t_list * neighborsB = graphGetNeighbors(graph, b); 
		float airTimeA = ((long) arrayGet(airtimes, a)) / (float) totalTime;

		if(airTimeA > 1 || airTimeA < 0){
			printf("Error! Node %d airtime value is not between 0 and 1! AT (Raw)=%ld Time=%ld Airtime(%%)=%.2f\n", a, (long) arrayGet(airtimes, a), totalTime, airTimeA);
			exit(1);
		}	
		
		arrayClear(auxNeighbA);
		int * neighbor;
		//printf("A Neighbors: ");
		arraySet(auxNeighbA, a, (void *) (long) 1);
		for (neighbor = listBegin(neighborsA); neighbor; neighbor = listNext(neighborsA)) {
			if (!graphCheckLinkConflict(graph, a, * neighbor)) continue; //Neighbors must conflict directly
			arraySet(auxNeighbA, * neighbor, (void *) (long) 1);
			//printf("%d, ", * neighbor);
		}
		//printf("\n");
		float airTimeProductB = 1;
		//printf("B - A Neighbors: ");
		for (neighbor = listBegin(neighborsB); neighbor; neighbor = listNext(neighborsB)) {
			if (!graphCheckLinkConflict(graph, b, * neighbor)) continue;
			if(arrayGet(auxNeighbA, * neighbor) == 0) { //If Neighbor of B is not neighbor of A
				//printf("%d, ", * neighbor);

				int nghbrAirTimeExtraInterval = 0;
				if((long) arrayGet(nodeTransmittingSince, * neighbor) > 0 && (long) arrayGet(nodeTransmittingSince, * neighbor) != totalTime){
					nghbrAirTimeExtraInterval = totalTime - (long) arrayGet(nodeTransmittingSince, * neighbor);
					printf("Neighbor %d has a ongoing transmission! Time=%ld TransmittingSince=%ld TotalAirTime=%ld\n", * neighbor, totalTime, (long) arrayGet(nodeTransmittingSince, * neighbor), (long) arrayGet(airtimes, * neighbor));
				}

				float airTimeNeigh = ((long) arrayGet(airtimes, * neighbor) + nghbrAirTimeExtraInterval) / (float) totalTime;
				if(airTimeNeigh > 1 || airTimeNeigh < 0){
					printf("Error! Airtime value is not between 0 and 1");
					exit(1);
				}
				airTimeProductB *= 1 - airTimeNeigh;
			}
		}
		//printf("\n");

		if((long) arrayGet(nodeTransmittingSince, a) > 0 && (long) arrayGet(nodeTransmittingSince, a) != totalTime){
			int nodeAirTimeExtraInterval = totalTime - (long) arrayGet(nodeTransmittingSince, a);
			airTimeA += (nodeAirTimeExtraInterval / (float) totalTime);
			//printf("Node %d has a ongoing transmission! Time=%ld TransmittingSince=%ld TotalAirTime=%ld\n", a, totalTime, (long) arrayGet(nodeTransmittingSince, a), (long) arrayGet(airtimes, a));
		}

		long nodeBusyTimeExtraInterval = 0;
		if((long) arrayGet(nodeBusySince, b) > 0 && (long) arrayGet(nodeBusySince, b) != totalTime){ //The node is still detecting the medium as busy, we need to count the time that it has been detecting the medium as busy until now.
			nodeBusyTimeExtraInterval = totalTime - (long) arrayGet(nodeBusySince, b);
			//printf("Node %d is detecting medium as busy! Time=%ld BusySince=%ld TotalBusyTime=%ld\n", b, totalTime, (long) arrayGet(nodeBusySince, b), (long) arrayGet(busytimes,b));
		}
		
		float idleB = 1 - (((long) arrayGet(busytimes, b) + nodeBusyTimeExtraInterval) / (float) totalTime);
		if(idleB > 1 || idleB < 0){
			printf("Error! Idle Time value is not between 0 and 1");
			exit(1);
		}

		if( (int) ((1 - idleB) * 1000000) < (int) (airTimeA * 1000000)){
			printf("Error! B (Node %d) Busy Time value is smaller than the airtime of A (Node %d) = %f vs %f\n",b,a, 1 - idleB, airTimeA);
			exit(1);
		}
		float collisionProbAB = (1 - idleB) - (airTimeA * airTimeProductB);
		collisionProbabilities[f] = collisionProbAB;
		//printf("Link %d -> %d - AirTime A: %f | Idle B: %f | P_col: %f\n", a, b, airTimeA, idleB, collisionProbabilities[f]);
	}
	return collisionProbabilities;
}

double microsecondsToSimTime(t_array * frameTxDurations, int flowId, long microseconds){
	return microseconds * GRAPH_MULTIPLIER / (long) arrayGet(frameTxDurations, flowId); 
}

double getAverageBackoffBasedOnRetries(t_array * frameTxDurations, int flowId, int retries, float slotTime){
	int initialCW = 15;
	double backoffInSeconds = (((initialCW + 1) * pow(2, retries) - 1) / 2) * slotTime;
	//printf("Backoff for the retry %d is %lf (ms) %f\n", retries, backoffInMicroSeconds, (((initialCW + 1) * pow(2, retries) - 1)/2) * slotTime);
	double backoffSimTime = microsecondsToSimTime(frameTxDurations, flowId, backoffInSeconds * 1000000); 
	//printf("Backoff for the retry %d is %lf (ms) %f\n", retries, backoffInSeconds, backoffSimTime);
	return backoffSimTime;
}

t_return * simulationSimulate(t_graph * graph, t_array * paths, t_array * flowTimes, t_array * frameTxDurations) {

	int * linkIndexBase;
	t_graph * conflict;
	t_array * path;
	t_array * backoff;
	t_list * neighbors, * nodeQueue;
	t_list * waitingNodes, * onTransmissionPackets;
	t_array * blockedLinks, * priorityBlockedLinks, * priorityBlockedNodes;
	t_packet * newPacket, * packet, * otherPacket;
	t_state * oldState, * state;
	t_stateStorage * stateStorage;
	t_array * deliveredPacketsFlows;
	t_weight time, oldTime, delta, oldDelta;
	int i, j, k;
	int * link;
	double deliveredPackets;
	//double oldDeliveredPackets;
	int slots;
	int numberOfFlows;
	long node, lastNode, node2;
	int * nodep;
	float meanTime;
	//float meanInterval, oldMeanInterval, meanDelivery;
	t_queues * queues;
	int lookAhead = 1;
	int maxDeliveredPerFlow = 100;
	float alfa = 0.8;
	double tmp;
	int maxFlowsPerNode = 0;
	t_array * flowsPerNode;
	int haveToSaveState;
	int numberOfStates = 1;
	//float slotTime = 0.00002; //20us
	float slotTime = 0.000009; //9us
	//float txTime = frameTxDuration; //12ms
	//float txTime = 0.012; //12ms
	t_weight * airTime;
	double * backoffUnit;
	unsigned char * numberOfRetries;
	int numberOfLinks = 0;
	//double successProb1, successProb2;
	t_weight targetTime = TIME_INFINITY;
	t_list * activeNodes;
	t_array * scheduleFlowTime;
	int scheduleTime;
	t_array * idPacketFlows, * delayFlows;
	t_array * permanentDeliveredPacketsFlows, * permanentSentPacketsFlows;
	int flowStarved = 0;
	
	t_return * r;

	float * deliveredPacketsPerFlow, * oldDeliveredPacketsPerFlow, * meanDeliveryPerFlow, 
		 * oldMeanIntervalPerFlow, * meanSentPerFlow, * oldSentPacketsPerFlow, * meanDelayFlows, * oldDelayFlows;
	//float * meanIntervalPerFlow;

	numberOfFlows = arrayLength(paths);

	scheduleFlowTime = arrayNew(numberOfFlows);

	deliveredPacketsFlows = arrayNew(numberOfFlows);
	for (i = 0; i < numberOfFlows; i++) arraySet(deliveredPacketsFlows, i, 0);

	idPacketFlows = arrayNew(numberOfFlows);
	for (i = 0; i < numberOfFlows; i++) arraySet(idPacketFlows, i, 0);

	permanentDeliveredPacketsFlows = arrayNew(numberOfFlows);
	for (i = 0; i < numberOfFlows; i++) arraySet(permanentDeliveredPacketsFlows, i, 0);
	
	delayFlows = arrayNew(numberOfFlows);
	for (i = 0; i < numberOfFlows; i++) arraySet(delayFlows, i, 0);
	
	permanentSentPacketsFlows = arrayNew(numberOfFlows);
	for (i = 0; i < numberOfFlows; i++) arraySet(permanentSentPacketsFlows, i, 0);

	int nodeNumber = graphSize(graph);

#ifdef USE_COLLISION
	t_array * permanentNodeAirTime, * permanentNodeBusyTime, * nodeTransmittingSince, * nodeBusySince, * nodeIsBusy;
	float * collisionProbPerFlow;

	nodeTransmittingSince = arrayNew(nodeNumber);
	for (i = 0; i < nodeNumber; i++) arraySet(nodeTransmittingSince, i, (void *) (long) -1);

	permanentNodeAirTime = arrayNew(nodeNumber);
	for (i = 0; i < nodeNumber; i++) arraySet(permanentNodeAirTime, i, 0);

	permanentNodeBusyTime = arrayNew(nodeNumber);
	for (i = 0; i < nodeNumber; i++) arraySet(permanentNodeBusyTime, i, 0);

	nodeBusySince = arrayNew(nodeNumber);
	for (i = 0; i < nodeNumber; i++) arraySet(nodeBusySince, i, (void *) (long) -1);

	nodeIsBusy = arrayNew(nodeNumber);
	for (i = 0; i < nodeNumber; i++) arraySet(nodeIsBusy, i, 0);
#endif

	double * powerRXByNode;
	MALLOC(powerRXByNode, sizeof(double) * nodeNumber);
	for (i = 0; i < nodeNumber; i++) powerRXByNode[i] = dbmToW(NOISE); //Power received by each node (APs), initialized with Noise

	t_array * isNodeAReceiver;
	isNodeAReceiver = arrayNew(nodeNumber);
	for (i = 0; i < nodeNumber; i++) arraySet(isNodeAReceiver, i, 0);

	t_transmission * nodesTransmissions;
	MALLOC(nodesTransmissions, sizeof(t_transmission) * nodeNumber);
	memset(nodesTransmissions, 0, nodeNumber * sizeof(t_transmission));

	MALLOC(deliveredPacketsPerFlow, sizeof(float) * numberOfFlows);
	MALLOC(oldDeliveredPacketsPerFlow, sizeof(float) * numberOfFlows);
	MALLOC(meanDeliveryPerFlow, sizeof(float) * numberOfFlows);
	//MALLOC(meanIntervalPerFlow, sizeof(float) * numberOfFlows);
	MALLOC(oldMeanIntervalPerFlow, sizeof(float) * numberOfFlows);
	
	MALLOC(meanSentPerFlow, sizeof(float) * numberOfFlows);
	MALLOC(oldSentPacketsPerFlow, sizeof(float) * numberOfFlows);
	
	MALLOC(meanDelayFlows, sizeof(float) * numberOfFlows);
	MALLOC(oldDelayFlows, sizeof(float) * numberOfFlows);

	for (i = 0; i < numberOfFlows; i++){
		deliveredPacketsPerFlow[i] = 0.0f;
		oldDeliveredPacketsPerFlow[i] = 0.0f;
		meanDeliveryPerFlow[i] = 0.0f;
		//meanIntervalPerFlow[j] = 0.0f;
		oldMeanIntervalPerFlow[i] = 0.0f;
		meanSentPerFlow[i] = 0.0f;
		oldSentPacketsPerFlow[i] = 0.0f;
		meanDelayFlows[i] = 0.0f;
		oldDelayFlows[i] = 0.0f;
	}

	flowsPerNode = arrayNew(graphSize(graph));
	arrayClear(flowsPerNode);
	for (i = 0; i < numberOfFlows; i++) {
		//printf("Flow %d - FlowTime=%d FrameTxDuration=%d us\n" , i, (int) arrayGet(flowTimes, i), (int) arrayGet(frameTxDurations, i));
		arraySet(scheduleFlowTime,i,arrayGet(flowTimes, i));

		node = (long) arrayGet(arrayGet(paths, i), 0);
		arrayInc(flowsPerNode, node);
		if ((long) arrayGet(flowsPerNode, node) > maxFlowsPerNode) maxFlowsPerNode = (long) arrayGet(flowsPerNode, node);

		numberOfLinks += (arrayLength(arrayGet(paths, i)) - 1);
	}

	arrayFree(flowsPerNode);
	free(flowsPerNode);

	int flowToSaveState = 0;
	double bestProbability = 0;


	MALLOC(airTime, sizeof(t_weight) * numberOfLinks);
	MALLOC(numberOfRetries, sizeof(unsigned char) * numberOfLinks);
	MALLOC(backoffUnit, sizeof(double) * numberOfLinks);
	k = 0;
	for (i = 0; i < numberOfFlows; i++) {

		for (j = 1; j < arrayLength(arrayGet(paths, i)); j++) {

			lastNode = (long) arrayGet(arrayGet(paths, i), j - 1);
			node = (long) arrayGet(arrayGet(paths, i), j);
			tmp = getLinkSuccessProb(graph, lastNode, node);
			airTime[k] = GRAPH_MULTIPLIER * ((tmp * (1 + (1-tmp) * (2 + (1-tmp) * 3))) + 4 * (1-tmp) * (1-tmp) * (1-tmp));
			numberOfRetries[k] = round((double) airTime[k] / (double) GRAPH_MULTIPLIER);
			// backoffUnit[k] = ((tmp * (15.5 + (1-tmp) * (47 + (1-tmp) * 110.5))) + 238 * (1-tmp) * (1-tmp) * (1-tmp)); //802.11b
			backoffUnit[k] = ((tmp * (7.5 + (1-tmp) * (23 + (1-tmp) * 54.5))) + 118 * (1-tmp) * (1-tmp) * (1-tmp)); //802.11g
			backoffUnit[k] /= ((1 << numberOfRetries[k]) - 1);
			airTime[k] /= numberOfRetries[k];

			if (tmp > bestProbability){
				bestProbability = tmp;
				flowToSaveState = i;
			}

//			airTime[k] = GRAPH_MULTIPLIER;
//printf("Airtime = %lu, numberOfRetries = %hhu, backoffUnit = %f, tmp = %f\n", airTime[k], numberOfRetries[k], backoffUnit[k], tmp);
			k++;
		}
	}

	backoff = arrayNew(graphSize(graph));
	arrayClear(backoff);


	for (i = 0; i < numberOfFlows; i++) {
		for (j = 1; j < arrayLength(arrayGet(paths, i)); j++) {
			int nodeId = (long) arrayGet(arrayGet(paths, i), j);
			arraySet(isNodeAReceiver, nodeId, (void *) (long) 1);
		}
	}


	t_transmitters * transmitterNodes;
	
	MALLOC(transmitterNodes, sizeof(t_transmitters) * nodeNumber);
	memset(transmitterNodes, 0, nodeNumber * sizeof(t_transmitters));
	for (i = 0; i < nodeNumber; i++){
		nodesTransmissions[i].ongoing = 0;
		if(arrayGet(isNodeAReceiver,i)){
			transmitterNodes[i].nodes = listNew();
		}
	}

	/*
	 * Compute conflict graph for the input paths.
	 */
	MALLOC(linkIndexBase, sizeof(int) * numberOfFlows);
	conflict = simulationConflictGraph(graph, paths, linkIndexBase);
//graphPrint(conflict);
	/*
	 * Allocate queueing information.
	 */
	queues = queuesNew(graphSize(graph), 2 * maxFlowsPerNode);
	queuesAddPaths(queues, paths);
	activeNodes = queuesActiveNodes(queues);

	/*
	 * We'll keep an updated state of the links which 
	 * are currently blocked.
	 */
	blockedLinks = arrayNew(graphSize(conflict));
	priorityBlockedLinks = arrayNew(graphSize(conflict));
	priorityBlockedNodes = arrayNew(graphSize(graph));
	arrayClear(blockedLinks);

	/*
	 * We'll keep track of the states here.
	 */
	stateStorage = stateStorageNew(STATE_HASH_SIZE);
	slots = linkIndexBase[arrayLength(paths) - 1] + arrayLength(arrayGet(paths, arrayLength(paths) - 1)) - 1;

	/*
	 * We'll keep track of the time here.
	 */
	time = 0.0;

	/*
	 * We also keep track of 'delta', the interval
	 * until the next event. Since we don't know
	 * the value beforehand, we must computed.
	 */
	delta = TIME_INFINITY;

	/*
	 * Finally, we keep track of the number of
	 * delivered packets.
	 */
	deliveredPackets = 0;

	/*
	 * We'll have a list for nodes waiting to 
	 * transmit and a list for packets on transmission.
	 */
	waitingNodes = listNew();
	onTransmissionPackets = listNew();

	/*
	 * Build an initial state.
	 */
	state = stateNew(slots, numberOfFlows);

	/* Return */
	MALLOC(r, sizeof(t_return));
	MALLOC(r->meanIntervalPerFlow, sizeof(float) * numberOfFlows);
	MALLOC(r->packetsLossPerFlow, sizeof(float) * numberOfFlows);
	MALLOC(r->delayFlows, sizeof(float) * numberOfFlows);

	MALLOC(r->optimal, sizeof(t_optimal_cycle));
	MALLOC(r->optimal->packetDeliveredBetweenStates, sizeof(float) * numberOfFlows);
	MALLOC(r->optimal->packetSentBetweenStates, sizeof(float) * numberOfFlows);
	MALLOC(r->optimal->timeBetweenStates, sizeof(float) * numberOfFlows);
	/*
	 * Initialization: iterate through all flows and put
	 * their first packets either on transmission, on backoff
	 * or on buffer.
	 */
	for (i = 0; i < numberOfFlows; i++) {

		path = arrayGet(paths, i);

		MALLOC(newPacket, sizeof(t_packet));
		arrayInc(idPacketFlows, i);
		newPacket->id = (long) arrayGet(idPacketFlows, i);
		newPacket->initialTime = time;
		newPacket->flow = i;
#ifdef USE_INTERFERENCE
				newPacket->deliveryProbability = 0.0;
#else
				newPacket->deliveryProbability = 1.0;
#endif

		/*
		 * Is the necessary link blocked?
		 */
		if (arrayGet(blockedLinks, simulationConflictNodeIndex(linkIndexBase, i, 0))) {

			/*
			 * Yes, packet stays in hop 0.
			 */
			newPacket->currentHop = 0;

			/*
			 * In this first set of transmissions, we do not simulate
			 * the backoff because all nodes would have their backoff
			 * couters at the same time. Hence, we skip this useless
			 * step and go ahead transmitting packets. Nevertheless,
			 * a node may not be able to transmit a packet right away
			 * because of another previously scheduled conflicting packet.
			 * In this case, the packet to be transmitted must be kept 
			 * on the transmitters buffer for another opportunity. There
			 * are two distinct scenarios that can lead to this situation:
			 * In the most probable scenario, we'll keep this blocked packet 
			 * in the backoff buffer of the node (i.e., we assume it was in the
			 * backoff buffer, the backoff counter has reached zero and now 
			 * the node must wait for an opportunity to transmit). However, 
			 * in case of multiple flows rooted at the same node, this spot (the 
			 * backoff buffer) might already be occupied. In this case, 
			 * we leave the packet at the node's regular buffer.
			 */
			if (arrayGet(backoff, (long) arrayGet(path, 0))) {

				/*
				 * Case 1: backoff buffer is already taken.
				 * Add the packet to the node's queue.
				 */
				queuesAddPacket(queues, newPacket, (long) arrayGet(path, 0));

				/*
				 * Add the information about this packet staying on the
				 * buffer to the current state.
				 */
				stateAddBuffer(state, simulationConflictNodeIndex(linkIndexBase, i, newPacket->currentHop));
			}
			else {

				newPacket->retries = 0;
				newPacket->maxRetries = numberOfRetries[simulationConflictNodeIndex(linkIndexBase, newPacket->flow, newPacket->currentHop)];
				newPacket->ETA = 0; // First backoff is already done.
				newPacket->waitingSince = 0;
				arraySet(backoff, (long) arrayGet(path, 0), newPacket);
				listAdd(waitingNodes, (void *) (((long) arrayGet(path, 0)) + 1));

				stateAddTransmission(state, simulationConflictNodeIndex(linkIndexBase, i, 0), newPacket->ETA, 1, newPacket->retries, 0);
			}
		}
		else {

			/*
			 * No, it is transmitted. We code that
			 * by saying the packet is in the -1 hop.
			 */
			newPacket->currentHop = -1;
//printf("Acessing pos %d with value %lu\n", simulationConflictNodeIndex(linkIndexBase, i, 0), airTime[simulationConflictNodeIndex(linkIndexBase, i, 0)]);
			newPacket->ETA = airTime[simulationConflictNodeIndex(linkIndexBase, i, 0)];
#ifndef USE_INTERFERENCE
			tmp = 1 - sqrt(getLinkSuccessProb(graph, (long) arrayGet(path, 0), (long) arrayGet(path, 1)));
			newPacket->deliveryProbability *= (1 - tmp * tmp * tmp * tmp);
#endif
			/*
			 * Fill also information regarding the backoff.
			 */
			newPacket->retries = 0;
			newPacket->maxRetries = numberOfRetries[simulationConflictNodeIndex(linkIndexBase, i, 0)];
			arraySet(backoff, (long) arrayGet(path, 0), newPacket);

			/*
			 * Update delta, if necessary.
			 */

			if (delta > newPacket->ETA) {
				delta = newPacket->ETA;
			}

			/*
			 * Block links.
			 */
			neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, i, 0));
			for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

				arrayInc(blockedLinks, * link);
			}

			int nodeId = (long) arrayGet(arrayGet(paths, i), 0);

#ifdef USE_COLLISION
			//printf("Node %d transmitting blocking nodes: ", nodeId);
			neighbors = graphGetNeighbors(graph, nodeId); //Transmittion directly blocked! (Different from conflict graph!)
			for (nodep = listBegin(neighbors); nodep; nodep = listNext(neighbors)) {
				if(graphCheckLinkConflict(graph, nodeId, * nodep)){
					//printf("%d, ", * nodep);
					if((long) arrayGet(nodeIsBusy, * nodep) == 0){ //If the node is the first to block nodep, count the initial blockage time.
						arraySet(nodeBusySince, * nodep, (void *) (long) time);
					}
					arrayInc(nodeIsBusy, * nodep);
				}
			}
			//printf("\n");
#endif

			/*
			 * Add the transmission information to the current state.
			 */
			stateAddTransmission(state, simulationConflictNodeIndex(linkIndexBase, i, 0), newPacket->ETA, 0, newPacket->retries, 0);

			/*
			 * Also add it to the onTransmissionPackets list,
			 * so that we know this packet is disputing
			 * the wireless medium.
			 */
			listAdd(onTransmissionPackets, newPacket);

#ifdef USE_COLLISION
			//printf("Node %d transmitting since: %ld\n", nodeId, time);
			arraySet(nodeTransmittingSince, nodeId, (void *) (long) time);
#endif

			int receiver_node = (long) arrayGet(arrayGet(paths, i), 1);
			//printf("Receiver is Node %d\n",receiver_node);

			//setTransmissionStart(graph, nodeId, receiver_node, newPacket->flow, frameTxDurations, isNodeAReceiver, nodesTransmissions, transmitterNodes, powerRXByNode, time);
			setTransmissionStart(graph, nodeId, receiver_node, newPacket->flow, newPacket->ETA, isNodeAReceiver, nodesTransmissions, transmitterNodes, powerRXByNode, time);

			//Cannot generate another packet imediatelly, since the next packet will arrive only at the next Flow Time.
			///*
			// * We'll generate another packet for this flow. 
			// */
			//
			//MALLOC(newPacket, sizeof(t_packet));
			//arrayInc(idPacketFlows, i);
			//newPacket->id = arrayGet(idPacketFlows, i);
			//newPacket->initialTime = time;
			//newPacket->currentHop = 0;
			//newPacket->flow = i;
			//newPacket->deliveryProbability = 1.0;
			//
			///*
			// * Place it on the ordinary buffer.
			// */
//
			//queuesAddPacket(queues, newPacket, (long) arrayGet(arrayGet(paths, newPacket->flow), 0));
			//stateAddBuffer(state, simulationConflictNodeIndex(linkIndexBase, newPacket->flow, newPacket->currentHop));
			
		}
	}

	stateSetCurrentTime(state, 0.0);
	stateSetDeliveredPackets(state, 0);
	stateSetDeliveredPacketsFlows(state, permanentDeliveredPacketsFlows);
	stateSetSentPacketsFlows(state, permanentSentPacketsFlows);
	stateSetDelayFlows(state, delayFlows);
//printf("At " WEIGHT_FORMAT ":", time);
//statePrint(state);
	stateLookupAndStore(state, stateStorage);

	/*
	 * Main loop:
	 * 0) Update backoff counters.
	 * 1) Loop through the packets of the onTransmissionPackets,
	 * updating the remaining transmission time and updating delta.
	 * If the new ETA is 0, handle the packet arrival.
	 * 2) Loop through the waitingNodes list trying to 
	 * transmit each packet and (possibly) updating delta.
	 */
	while(1) {

		haveToSaveState = 0;

		/*
		 * Clear some variables.
		 */
		state = stateNew(slots, numberOfFlows);
		arrayClear(priorityBlockedLinks);
		arrayClear(priorityBlockedNodes);

		/*
		 * Update time variables.
		 */
		time += delta;
		oldDelta = delta;
		delta = TIME_INFINITY;
		// printf("Simulation time: %ld\n",time);
		/*
		 * Update backoffs.
		 */
		for (node = (long) listBegin(activeNodes); node; node = (long) listNext(activeNodes)) {

			node--;

			if ((packet = arrayGet(backoff, node)) == NULL) continue ;

			/*
			 * The packet in the backoff buffer can be under transmission.
			 * We ignore those.
			 */
			if (packet->currentHop < 0) continue ;

			if (packet->ETA <= 0) continue ;

			/*
			 * See if any of the ongoing transmissions affects 
			 * the backoff counter (prevents it from decreasing).
			 */

			for (otherPacket = listBegin(onTransmissionPackets); otherPacket; otherPacket = listNext(onTransmissionPackets)) {

				node2 = (long) arrayGet(arrayGet(paths, otherPacket->flow), -otherPacket->currentHop - 1);

				//printf(">>>> N1: %d, N2: %d, GRAPH COST: %d, CONFLICT LIMIAR: %f\n", node, node2, graphGetCost(graph, node, node2), CONFLICT_LIMIAR);
				
				if (graphCheckLinkConflict(graph, node, node2)) {
					//printf("%d <-> %d CONFLICTS!\n", node, node2);
					break;
				} 
			}

			if (!otherPacket) {

				/*
				 * No neighbor was transmitting.
				 * Backoff counter is decreased.
				 */

				//printf("Decreasing backoff of node %d\n", node);

				packet->ETA -= oldDelta;
			}
		}

		/*
		 * Update status of the packets being transmitted.
		 */

		for (packet = listBegin(onTransmissionPackets); packet; packet = listNext(onTransmissionPackets)) {

			packet->ETA -= oldDelta;

			if (packet->ETA <= 0) {

				if (packet->ETA < 0){
					printf("Error: Packet transmission ended, but ETA is negative! %ld\n", packet->ETA);
					exit(1);
				}

				/*
				 * This packet has just arrived at its
				 * next hop. Fix the fields.
				 */
				packet->currentHop *= -1;

//printf("At time %ld, Packet just arrived at hop %d for flow %d with probability %f\n", time, packet->currentHop, packet->flow, packet->deliveryProbability);
				/*
				 * Unblock (or at least decrease its
				 * contribution) the links previous
				 * blocked.
				 */
				neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop - 1));
				for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

					arrayDec(blockedLinks, * link);
				}

				/*
				 * Remove the packet from the onTransmissionPackets list.
				 */
				listDelCurrent(onTransmissionPackets);

				int nodeId = (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop - 1);

				//printf("Node %d finished transmission at: %ld\n", nodeId, time);

#ifdef USE_COLLISION
				neighbors = graphGetNeighbors(graph, nodeId);
				//printf("Node %d TX END unblocking nodes: ", nodeId);
				for (nodep = listBegin(neighbors); nodep; nodep = listNext(neighbors)) {
					if(graphCheckLinkConflict(graph, nodeId, * nodep)){
						//printf("%d, ", * nodep);
						arrayDec(nodeIsBusy, * nodep);
						if((long) arrayGet(nodeIsBusy, * nodep) == 0){ //The nodep is not blocked by any other node.
							int nodeBusyTime = (long) time - (long) arrayGet(nodeBusySince, * nodep);
							if (nodeBusyTime < 0){
								printf("Error! Node Idle Time Negative!");
								exit(0);
							}
							arraySet(permanentNodeBusyTime, * nodep, nodeBusyTime + arrayGet(permanentNodeBusyTime, * nodep));
							arraySet(nodeBusySince, * nodep, (void *) (long) -1);
							//printf("Node %d is not idle anymore. IdleTime: %ld (Total:%ld)\n", * nodep, nodeBusyTime, arrayGet(permanentNodeIdleTime, * nodep));
						}
					}
				}
				//printf("\n");
#endif
				
#ifdef USE_COLLISION			
				int txSince = (long) arrayGet(nodeTransmittingSince, nodeId);
				int packetAirTime = time - txSince;

				arraySet(nodeTransmittingSince, nodeId, (void *) (long) -1);
				if (packetAirTime < 0){
					printf("Error! Packet Airtime Negative!");
					exit(0);
				}
				if(packetAirTime + (long) arrayGet(permanentNodeAirTime, nodeId) > time){
					printf("Error! Packet Airtime is greater than simulation time!!");
					exit(0);
				}
				arraySet(permanentNodeAirTime, nodeId, (void *) (long) (packetAirTime + (long) arrayGet(permanentNodeAirTime, nodeId)));
				//printf("Node %d Packet Airtime: %d (Total: %d)\n", nodeId, packetAirTime, (int) arrayGet(permanentNodeAirTime, nodeId));
#endif

				int receiver_node = (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop);
				//printf("Receiver is Node %d\n",receiver_node);
				setTransmissionEnd(graph, nodeId, receiver_node, packet->flow, flowTimes, isNodeAReceiver, nodesTransmissions, transmitterNodes, powerRXByNode, time);
				packet->deliveryProbability = packet->deliveryProbability + (1 - packet->deliveryProbability) * nodesTransmissions[nodeId].successRate;

				/*
				 * But did the packet really arrive, or do we need more
				 * retransmissions?
				 */
				//printf("Flow %d Packet MAX Retries: %d\n",packet->flow, packet->maxRetries);
				if (++packet->retries < packet->maxRetries) {

					/*
					 * We need more retries. Put the packet 
					 * back on the source node's backoff buffer.
					 * We do this by decreasing currentHop and
					 * reseting the backoff counter.
					 */

					packet->currentHop--;
//					packet->ETA = (((32 * (1 << packet->retries) - 1) / 2.0) * slotTime / txTime) * GRAPH_MULTIPLIER;
					packet->ETA = ((backoffUnit[simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop)] * 
							(1 << packet->retries)) * slotTime / ((long) arrayGet(frameTxDurations,packet->flow)/1000000.0)) * GRAPH_MULTIPLIER;
					packet->waitingSince = time;

					listAdd(waitingNodes, (void *) (((long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop)) + 1));

					stateAddTransmission(state, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop), packet->ETA, 1, packet->retries, time - packet->waitingSince);
				}
				else {

					/*
					 * This transmission is definetly done. We have
					 * to place the next packet on the backoff buffer 
					 * of the source node (if one exists).
					 */

					node = (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop - 1);
					if (queuesSize(queues, node) > 0) {

						otherPacket = queuesFirst(queues, node);
						queuesDelPacket(queues, otherPacket, node);
						arraySet(backoff, node, otherPacket);

//						otherPacket->ETA = 0.025833333 * GRAPH_MULTIPLIER; // First backoff: 15.5 slots.
						otherPacket->ETA = (backoffUnit[simulationConflictNodeIndex(linkIndexBase, otherPacket->flow, otherPacket->currentHop)] * 
								slotTime / ((long) arrayGet(frameTxDurations,otherPacket->flow)/1000000.0)) * GRAPH_MULTIPLIER; // First backoff.
						otherPacket->waitingSince = time;
						otherPacket->retries = 0;
						otherPacket->maxRetries = numberOfRetries[simulationConflictNodeIndex(linkIndexBase, otherPacket->flow, otherPacket->currentHop)];
						listAdd(waitingNodes, (void *) (((long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop - 1)) + 1));

						stateAddTransmission(state, simulationConflictNodeIndex(linkIndexBase, otherPacket->flow, otherPacket->currentHop), otherPacket->ETA, 1, otherPacket->retries, time - otherPacket->waitingSince);
					}
					else {

						arraySet(backoff, node, NULL);
					}

					/*
					 * Has the packet arrived in its final
					 * destination?
					 */
					if (packet->currentHop == arrayLength(arrayGet(paths, packet->flow)) - 1) {

						/*
						 * Yes. Update the number of delivered packets and
						 * free the packet.
						 */
						//arrayInc(permanentDeliveredPacketsFlows, packet->flow);

						arraySet(permanentDeliveredPacketsFlows, packet->flow, (void *) ((long) (packet->deliveryProbability * GRAPH_MULTIPLIER) + (long) arrayGet(permanentDeliveredPacketsFlows, packet->flow)));
						//printf("Packet of Flow %d delivered with probability %f. (Total Delivered:%f)\n", packet->flow, packet->deliveryProbability, ((long) arrayGet(permanentDeliveredPacketsFlows, packet->flow)) / (float) GRAPH_MULTIPLIER);

						//printf("Packet Flow %d ID=%d", packet->flow, packet->id);
						arrayInc(permanentSentPacketsFlows, packet->flow);
						//printf("Packet of Flow %d sent. (Total Sent:%ld)\n",packet->flow, arrayGet(permanentSentPacketsFlows, packet->flow));
						//printf("DELAY FLOW %d: %ld",packet->flow, (long) arrayGet(delayFlows, packet->flow));

						//arraySet(delayFlows, packet->flow, (long) arrayGet(delayFlows, packet->flow) + (time - packet->initialTime));
						
						//printf("DELAY FLOW AFTER %d:  %ld",packet->flow, (long) arrayGet(delayFlows, packet->flow));
						arrayInc(deliveredPacketsFlows, packet->flow);

						deliveredPackets += packet->deliveryProbability;
						deliveredPacketsPerFlow[packet->flow] = packet->deliveryProbability + deliveredPacketsPerFlow[packet->flow];

						//printf("time %ld: Packet just delivered for flow %d\n", time, packet->flow);
				//		printf("Packet just delivered for flow %d: %f vs. %f\n", packet->flow, packet->deliveryProbability, deliveredPacketsPerFlow[packet->flow]);
						free(packet);
					}
					else {

						/*
						 * Add the packet to the node's queue. Then, if the node
						 * is not currently performing a backoff, take the
						 * first packet on the queue and start the backoff procedure. 
						 */
						queuesAddPacket(queues, packet, (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop));
						if (!arrayGet(backoff, (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop))) {

							otherPacket = queuesFirst(queues, (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop));
							queuesDelPacket(queues, otherPacket, (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop));
							arraySet(backoff, (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop), otherPacket);

							/* 
							 * Fill data regarding backoff.
							 */
//							otherPacket->ETA = 0.025833333 * GRAPH_MULTIPLIER; // First backoff: 15.5 slots.
							otherPacket->ETA = (backoffUnit[simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop)] 
									* slotTime / ((long) arrayGet(frameTxDurations,packet->flow)/1000000.0)) * GRAPH_MULTIPLIER; // First backoff.
							otherPacket->waitingSince = time;
							otherPacket->retries = 0;
							otherPacket->maxRetries = numberOfRetries[simulationConflictNodeIndex(linkIndexBase, otherPacket->flow, otherPacket->currentHop)];

							listAdd(waitingNodes, (void *) (((long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop)) + 1));
							stateAddTransmission(state, simulationConflictNodeIndex(linkIndexBase, otherPacket->flow, otherPacket->currentHop), otherPacket->ETA, 1, otherPacket->retries, time - otherPacket->waitingSince);
						}
					}
				}
			}
			else {

				/*
				 * This packet continues to be transmited.
				 * Update delta, if necessary.
				 */
				if (delta > packet->ETA) {

					delta = packet->ETA;
				}

				stateAddTransmission(state, simulationConflictNodeIndex(linkIndexBase, packet->flow, -packet->currentHop - 1), packet->ETA, 0, packet->retries, time - packet->waitingSince);
			}
		}


		/* Schedule */	
		// printf("Time %ld, OldDelta %ld\n", time, oldDelta);
		for (i = 0; i < numberOfFlows; i++) {
			scheduleTime = (long) arrayGet(scheduleFlowTime,i) - (long) oldDelta;
			if(scheduleTime <= 0){
				arrayInc(idPacketFlows, i); 
		
				MALLOC(newPacket, sizeof(t_packet));
				newPacket->id = (long) arrayGet(idPacketFlows, i); 
				newPacket->initialTime = time;
				newPacket->currentHop = 0;
				newPacket->flow = i;
#ifdef USE_INTERFERENCE
				newPacket->deliveryProbability = 0.0;
#else
				newPacket->deliveryProbability = 1.0;
#endif
				//newPacket->ETA = graphGetCost(graph, (long) arrayGet(arrayGet(paths, newPacket->flow), 0), (long) arrayGet(arrayGet(paths, newPacket->flow), 1)); //DOES THAT MAKE SENSE?
				//printf("New Packet Created - Time: %lu Flow: %d\n", time, newPacket->flow);
				queuesAddPacket(queues, newPacket, (long) arrayGet(arrayGet(paths, newPacket->flow), 0));
				if (!arrayGet(backoff, (long) arrayGet(arrayGet(paths, newPacket->flow), 0))) {
					otherPacket = queuesFirst(queues, (long) arrayGet(arrayGet(paths, newPacket->flow), 0));
					queuesDelPacket(queues, otherPacket, (long) arrayGet(arrayGet(paths, newPacket->flow), 0));
					arraySet(backoff, (long) arrayGet(arrayGet(paths, newPacket->flow), 0), otherPacket);

					// Fill data regarding backoff. ??
					//otherPacket->ETA = (backoffUnit[simulationConflictNodeIndex(linkIndexBase, newPacket->flow, newPacket->currentHop)] 
					//		* slotTime / ((int) arrayGet(frameTxDurations, newPacket->flow)/1000000.0)) * GRAPH_MULTIPLIER; // First backoff.
					otherPacket->ETA = 0;
					otherPacket->waitingSince = time;
					otherPacket->retries = 0;
					otherPacket->maxRetries = numberOfRetries[simulationConflictNodeIndex(linkIndexBase, otherPacket->flow, otherPacket->currentHop)];

					listAdd(waitingNodes, (void *) (((long) arrayGet(arrayGet(paths, newPacket->flow), newPacket->currentHop)) + 1));
					stateAddTransmission(state, simulationConflictNodeIndex(linkIndexBase, otherPacket->flow, otherPacket->currentHop), otherPacket->ETA, 1, otherPacket->retries, time - otherPacket->waitingSince);
				}
				arraySet(scheduleFlowTime, i, arrayGet(flowTimes, i));	
			} else {
				arraySet(scheduleFlowTime, i, (void *) (long) scheduleTime);
			}

			if(delta > (unsigned long) arrayGet(scheduleFlowTime,i)){
				delta = (unsigned long) arrayGet(scheduleFlowTime,i);
				//printf("2.delta %d\n", delta);
			}	
		}

		/*
		 * Now we loop through the list of the waiting nodes
		 * to see if we can transmit their packets.
		 */
		//printf("New Iteration of Waiting Nodes\n");
		for (node = (long) listBegin(waitingNodes); node; node = (long) listNext(waitingNodes)) {

			/*
			 * Node is stored as node + 1 to avoid NULL values.
			 */
			node--;
//			printf("Node %d\n", node);
			/* 
			 * Always take the packet on the node's backoff buffer.
			 */
			packet = arrayGet(backoff, node);

			/*
			 * Is the packet still in backoff mode or ready to be
			 * transmitted?
			 */
			//printf("Node %d - PACKET ETA: %d\n", node, packet->ETA);
			if (packet->ETA > 0) {

				/* 
				 * Regardless of anything, we'll store into
				 * the state information that this transmition
				 * is ongoing (as a backoff).
				 */
				stateAddTransmission(state, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop), packet->ETA, 1, packet->retries, time - packet->waitingSince);

				/*
				 * Backoff is not over yet.
				 * At this point, we just have to 
				 * make sure the packet is not gonna suffer
				 * starvation. To this end, we check if there
				 * are nodes interfering with its backoff right 
				 * now. If there are, we do nothing. But if
				 * there are not, we place a priority block on
				 * every link rooted at neighbors of this node.
				 */
				for (otherPacket = listBegin(onTransmissionPackets); otherPacket; otherPacket = listNext(onTransmissionPackets)) {

					node2 = (long) arrayGet(arrayGet(paths, otherPacket->flow), -otherPacket->currentHop - 1);

					if (graphCheckLinkConflict(graph, node, node2)) break ;
				}

				//Starvation detection

				/*
				if((unsigned long) arrayGet(deliveredPacketsFlows, packet->flow) == 0){
					long total_delivered = (long) arrayGet(permanentDeliveredPacketsFlows, packet->flow) / (float) GRAPH_MULTIPLIER;
					if (total_delivered > 0){
						float interval = time / total_delivered;
						if(interval > airTime[simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop)]
						 && (total_delivered * (float) GRAPH_MULTIPLIER)/time < 0.0000001) {
							 exit(0);
						}
					}
				}
				*/

				if((unsigned long) arrayGet(deliveredPacketsFlows, packet->flow) == 0){
					long total_delivered = (long) arrayGet(permanentDeliveredPacketsFlows, packet->flow) / (float) GRAPH_MULTIPLIER;
					if (total_delivered > 0){
						//float interval = packet->waitingSince / total_delivered;
						if(time / total_delivered > packet->waitingSince / total_delivered * 100) {
							//printf("Flow %d starved!\n",packet->flow);
							//printf("Delivered: ");
							//for (i = 0; i < numberOfFlows; i++) {
							//	printf("F%d=%ld|",i, (unsigned long) arrayGet(deliveredPacketsFlows, i));
							//}
							//printf("\n");
							flowStarved = 1;
						}
					}
				} else if((unsigned long) arrayGet(permanentDeliveredPacketsFlows, packet->flow) / (float) GRAPH_MULTIPLIER == 0){
					long total_delivered = (long) arrayGet(deliveredPacketsFlows, packet->flow);
					if (total_delivered > 0){
						if(time / total_delivered > packet->waitingSince / total_delivered * 100) {
							flowStarved = 1;
							//getchar();
						}
					}
				}

				if (otherPacket) continue ;

				if (delta > packet->ETA) {

					delta = packet->ETA;
				}

//#ifdef OLD
				neighbors = graphGetNeighbors(graph, node);
				i = 0;
				for (nodep = listBegin(neighbors); nodep; nodep = listNext(neighbors)) {
#ifdef USE_INTERFERENCE
					if(graphCheckLinkConflict(graph, node, * nodep))
#endif
					if (arrayGet(backoff, * nodep)) i++;
				}

				if (time - packet->waitingSince <= i * 2 * GRAPH_MULTIPLIER) continue ;

				/*
				 * Lets priority block all neighbors.
				 */
				for (nodep = listBegin(neighbors); nodep; nodep = listNext(neighbors)) {
#ifdef USE_INTERFERENCE
					if(graphCheckLinkConflict(graph, node, * nodep))
#endif
					arraySet(priorityBlockedNodes, * nodep, (void *) 1);
				}
//#endif				
				continue ;
			}

			/*
			 * Is the necessary link blocked?
			 */
			if (arrayGet(blockedLinks, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop))) {

				/*
				 * Place a block on the priorityBlock.
				 */
				neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
				for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

					arrayInc(priorityBlockedLinks, * link);
				}

				stateAddTransmission(state, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop), packet->ETA, 1, packet->retries, time - packet->waitingSince);
				continue ;
			}

			/*
			 * is the link priority blocked?
			 */
			if (arrayGet(priorityBlockedLinks, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop))) {

				/*
				 * Place a block on the priorityBlock.
				 */
				neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
				for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

					arrayInc(priorityBlockedLinks, * link);
				}

				stateAddTransmission(state, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop), packet->ETA, 1, packet->retries, time - packet->waitingSince);
				continue ;
			}

			/*
			 * is the source node priority blocked?
			 */
			if (arrayGet(priorityBlockedNodes, (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop))) {

				/*
				 * Place a block on the priorityBlock.
				 */
				neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
				for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

					arrayInc(priorityBlockedLinks, * link);
				}

				stateAddTransmission(state, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop), packet->ETA, 1, packet->retries, time - packet->waitingSince);
				continue ;
			}

			/*
			 * If we got here, the link is not blocked in any way. Transmit the packet.
			 */

			path = arrayGet(paths, packet->flow);

			/*
			 * Block links.
			 */

			neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
			for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

				arrayInc(blockedLinks, * link);
			}

#ifdef USE_COLLISION
			//printf("Node %d transmitting blocking nodes: ", node);
			neighbors = graphGetNeighbors(graph, node); //Transmission directly blocked! (Different from conflict graph!)
			for (nodep = listBegin(neighbors); nodep; nodep = listNext(neighbors)) {
				if(graphCheckLinkConflict(graph, node, * nodep)){
					//printf("%d, ", * nodep);
					if((long) arrayGet(nodeIsBusy, * nodep) == 0){ //If the node is the first to block nodep, count the initial blockage time.
						arraySet(nodeBusySince, * nodep, (void *) (long) time); //Set since when the node is blocked due to a busy medium detection.
					}
					arrayInc(nodeIsBusy, * nodep);
				}
			}
			//printf("\n");
#endif

			/*
			 * Packet is going to be transmitted. Check if this is the first link
			 * of the first flow, in which case, we have to save this state.
			 */
			if (packet->currentHop == 0 && packet->flow == flowToSaveState && packet->retries == 0) haveToSaveState = 1;
			//if (packet->currentHop == 0 && packet->retries == 0) haveToSaveState = 1;
			// printf("CURRENT HOP: %d FLOW: %d RETRIES: %d\n",packet->currentHop, packet->flow, packet->retries);

			/*
			 * Update hop and ETA.
			 */
//printf("Acessing pos %d with value %lu\n", simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop), airTime[simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop)]);
			packet->ETA = airTime[simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop)];
			packet->currentHop = -(packet->currentHop + 1);
			// printf("FLOW: %d, NEXT PACKET IN: %d\n", packet->flow, (int) arrayGet(scheduleFlowTime, packet->flow));
			stateAddTransmission(state, simulationConflictNodeIndex(linkIndexBase, packet->flow, -packet->currentHop - 1), packet->ETA, 0, packet->retries, time - packet->waitingSince);
			// printf("time %ld: transmiting packet for flow %d\n", time, packet->flow);
			// printf("time %ld: transmiting packet between %d and %d\n", time, (long) arrayGet(path, packet->currentHop), (long) arrayGet(path, packet->currentHop + 1));
			/*
			 * Move the packet to 
			 * the onTransmission list.
			 * Remove the node from the waitingNodes list.
			 */
			listAdd(onTransmissionPackets, packet);
			listDelCurrent(waitingNodes);

#ifdef USE_COLLISION			
			//printf("Node %d transmitting since: %ld\n", node, time);
			arraySet(nodeTransmittingSince, node, (void *) (long) time);
#endif

			int receiver_node = (long) arrayGet(path, -packet->currentHop);
			//printf("Receiver is Node %d\n",receiver_node);

			//setTransmissionStart(graph, node, receiver_node, packet->flow, frameTxDurations, isNodeAReceiver, nodesTransmissions, transmitterNodes, powerRXByNode, time);
			setTransmissionStart(graph, node, receiver_node, packet->flow, packet->ETA, isNodeAReceiver, nodesTransmissions, transmitterNodes, powerRXByNode, time);


			/*
			 * Update delta, if necessary.
			 */
			if (delta > packet->ETA) {

				delta = packet->ETA;
			}

			if (packet->retries == 0) {

				tmp = 1 - sqrt(getLinkSuccessProb(graph, (long) arrayGet(path, -packet->currentHop - 1),
									(long) arrayGet(path, -packet->currentHop)));
				packet->deliveryProbability *= (1 - tmp * tmp * tmp * tmp);

			}
			
			//if (packet->currentHop == -1) {
			//
			//	MALLOC(newPacket, sizeof(t_packet));
			//	newPacket->initialTime = time;
			//	newPacket->currentHop = 0;
			//	newPacket->flow = packet->flow;
			//	newPacket->deliveryProbability = 1.0;
			//	queuesAddPacket(queues, newPacket, (long) arrayGet(arrayGet(paths, newPacket->flow), 0));
			//}
			
		}

		//printf("\n");

		//printf(">>>>> END OF Iteration of Waiting Nodes\n");


		if (haveToSaveState) {

			for (i = (long) listBegin(activeNodes); i; i = (long) listNext(activeNodes)) {

				node = i - 1;

				/* 
				 * If the queue of the node is not empty,
				 * we shall place all packets in the 
				 * current state.
				 */
				if (queuesSize(queues, node) > 0) {

					nodeQueue = queuesNodeQueue(queues, node);
					for (packet = listBegin(nodeQueue); packet; packet = listNext(nodeQueue)) 
						stateAddBuffer(state, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
				}
			}
		}

//if (targetTime != TIME_INFINITY) {
//printf("At " WEIGHT_FORMAT ":", time);
//statePrint(state);
//}
		if (targetTime == TIME_INFINITY) {

			if (haveToSaveState) {
				stateSetCurrentTime(state, time);
				stateSetDeliveredPackets(state, deliveredPackets);

				stateSetDeliveredPacketsFlows(state, permanentDeliveredPacketsFlows);
				stateSetSentPacketsFlows(state, permanentSentPacketsFlows);
				stateSetDelayFlows(state, delayFlows);
			//	printf("State saved! Time: %d\n", state->currentTime);
//if (time > 10000){
//printf(WEIGHT_FORMAT "(%d) ", time, deliveredPackets);		
//fflush(stdout);
//break ;
//}
//printf("At " WEIGHT_FORMAT ":", time);
//statePrint(state);
				oldState = stateLookupAndStore(state, stateStorage);

				if (oldState != NULL) {
					for (i = 0; i < numberOfFlows; i++) {
					//	printf("Flow %d: %d pkts delivered\n",i,(unsigned long) arrayGet(deliveredPacketsFlows, i));
						if ((unsigned long) arrayGet(deliveredPacketsFlows, i) < 1) break ;
					}
					targetTime = time + stateGetCurrentTime(state) - stateGetCurrentTime(oldState);
					oldState = state;
//printf("setting targetTime to %lu\n", targetTime);
					continue ;
				}
//#ifdef OLD				
				else {

					numberOfStates++;
#define MAX_NUMBER_OF_STATES	100000
					if (numberOfStates >= MAX_NUMBER_OF_STATES) {


						for (int f = 0; f < numberOfFlows; f++) {

							long total_delivered = (long) arrayGet(permanentDeliveredPacketsFlows, f) / (float) GRAPH_MULTIPLIER;
							long total_sent = (long) arrayGet(permanentSentPacketsFlows, f);
							//printf("Flow %d - Time: %ld Total Sent: %ld Total Delivered: %ld\n",f,time, total_sent, total_delivered);
							if(total_delivered > 0){
								r->meanIntervalPerFlow[f] = time / total_delivered;
								r->packetsLossPerFlow[f] = 100 * (1 - (total_delivered / total_sent));	
							} else {
								// None delivered, All packets lost.
								r->meanIntervalPerFlow[f] = (float) TIME_INFINITY;
								r->packetsLossPerFlow[f] = 100; 
							}
							
							//r->delayFlows[f] = meanDelayFlows[f] / meanDeliveryPerFlow[f];	
						}
						r->isOptimal = 0;
						//printf("#States=%d MAX! ", numberOfStates);
						break;
					}
				}
//#endif				
			}
			else {
				// printf("State was not saved\n");
				stateFree(state);
				free(state);
			}
//#ifdef OLD


			if(flowStarved){

#ifdef USE_COLLISION
				collisionProbPerFlow = getCollisionProbability(graph, paths, permanentNodeAirTime, nodeTransmittingSince, nodeBusySince, permanentNodeBusyTime, time);
#endif

				for (int f = 0; f < numberOfFlows; f++) {

					double total_delivered = (long) arrayGet(permanentDeliveredPacketsFlows, f) / (float) GRAPH_MULTIPLIER;
					long total_sent = (long) arrayGet(permanentSentPacketsFlows, f);

#ifdef USE_COLLISION
					int flowRetries = numberOfRetries[simulationConflictNodeIndex(linkIndexBase, f, 0)]; //Expected Retries
					tmp = 1 - sqrt(getLinkSuccessProb(graph, (long) arrayGet(arrayGet(paths, f), 0), (long) arrayGet(arrayGet(paths, f), 1)));
					double deliveryProb = (1 - tmp * tmp * tmp * tmp);

					double deliveredPostCollisionAndErrors = total_sent * flowRetries * (1 - collisionProbPerFlow[f]) * deliveryProb;
					total_delivered = deliveredPostCollisionAndErrors;
#endif

					//printf("Flow %d - Time: %ld Total Sent: %ld Total Delivered: %ld\n",f,time, total_sent, total_delivered);
					if(total_delivered > 0){
						r->meanIntervalPerFlow[f] = time / total_delivered;
						r->packetsLossPerFlow[f] = 100 * (1 - (total_delivered / total_sent));	
					} else {
						// None delivered, All packets lost.
						r->meanIntervalPerFlow[f] = (float) TIME_INFINITY;
						r->packetsLossPerFlow[f] = 100; 
					}	
				}
				r->isOptimal = 0;
				//printf("#States=%d Starvation! ", numberOfStates);
				break;
			}
			/*
			 * Check if our time constraint has been reached.
			 */

			/*
			printf("Delivered: ");
			for (i = 0; i < numberOfFlows; i++) {
				printf("F%d=%ld|",i, (unsigned long) arrayGet(deliveredPacketsFlows, i));
			}
			printf("\n");
			*/
			
			for (i = 0; i < numberOfFlows; i++) {
			//	printf(">>>> Flow %d: %d pkts delivered\n",i,(unsigned long) arrayGet(deliveredPacketsFlows, i));
				if ((unsigned long) arrayGet(deliveredPacketsFlows, i) < 1) break ;
			}

			if (i == numberOfFlows) {

				for (i = 0; i < numberOfFlows; i++) arraySet(deliveredPacketsFlows, i, 0);
//printf("Closing cicle %d at time %ld with %f delivered packets\n", lookAhead, time, deliveredPackets);
				if (lookAhead > 1) {

					meanTime = meanTime * (1 - alfa) + (time - oldTime) * alfa;
					//meanDelivery = meanDelivery * (1 - alfa) + (deliveredPackets - oldDeliveredPackets) * alfa;
//printf("Diff cicle: time %ld | delivered packets %f\n", time - oldTime, deliveredPackets - oldDeliveredPackets);
//printf("Mean cicle: time %f | delivered packets %f\n", meanTime, meanDelivery);

					//printf("Cicle - Mean time %.2f (Diff: %ld)\n", meanTime, time - oldTime);
					for (int j = 0; j < numberOfFlows; j++){
						float meanDPF = meanDeliveryPerFlow[j] * (1 - alfa) + (deliveredPacketsPerFlow[j] - oldDeliveredPacketsPerFlow[j]) * alfa;
						//printf("FLOW %d - Mean delivered: %f (Diff: %f)\n", j, meanDPF, (deliveredPacketsPerFlow[j] - oldDeliveredPacketsPerFlow[j]));
						//printf("Flow: %d - Mean Delivery: %ld - DPF: %ld - OLD DPF: %ld\n", j, (long) arrayGet(meanDeliveryPerFlow, j), (long) arrayGet(deliveredPacketsPerFlow, j), (long) arrayGet(oldDeliveredPacketsPerFlow, j));
						meanDeliveryPerFlow[j] = meanDPF;
						meanSentPerFlow[j] = meanSentPerFlow[j] * (1 - alfa) + ((long) arrayGet(permanentSentPacketsFlows,j) - oldSentPacketsPerFlow[j]) * alfa;
						meanDelayFlows[j] = meanDelayFlows[j] + ((long) arrayGet(delayFlows,j) - oldDelayFlows[j]);
					}
				}
				else {

					meanTime = time;
					//meanDelivery = deliveredPackets;
					for (int j = 0; j < numberOfFlows; j++) {
						meanDeliveryPerFlow[j] = deliveredPacketsPerFlow[j];
						meanSentPerFlow[j] = (long) arrayGet(permanentSentPacketsFlows,j);
						meanDelayFlows[j] = (long) arrayGet(delayFlows,j);
					}
				}
				oldTime = time;
				//oldDeliveredPackets = deliveredPackets;
				//meanInterval = meanTime / meanDelivery; 
				for (int j = 0; j < numberOfFlows; j++) {
					oldDeliveredPacketsPerFlow[j] = deliveredPacketsPerFlow[j];
					oldSentPacketsPerFlow[j] = (long) arrayGet(permanentSentPacketsFlows,j);	
					oldDelayFlows[j] = (long) arrayGet(delayFlows,j);
					r->meanIntervalPerFlow[j] = meanTime / meanDeliveryPerFlow[j];
					//printf("FLOW: %d MEANDPF: %ld MEANIPF: %ld\n", j, arrayGet(meanDeliveryPerFlow, j), arrayGet(meanIntervalPerFlow,j));
				}

				lookAhead++;

				if (lookAhead > 30000) {

					int intervalsSmallDiff = 1;
					for (int j = 0; j < numberOfFlows; j++){
						float meanIntervalRatio = oldMeanIntervalPerFlow[j] / r->meanIntervalPerFlow[j];
						if(meanIntervalRatio < 0.99 && meanIntervalRatio > 1.01){
							intervalsSmallDiff = 0;
						}
					} 

					if (lookAhead > maxDeliveredPerFlow || intervalsSmallDiff) {
//printf("Search for cycle timed-out\n");

#ifdef USE_COLLISION
						collisionProbPerFlow = getCollisionProbability(graph, paths, permanentNodeAirTime, nodeTransmittingSince, nodeBusySince, permanentNodeBusyTime, time);
#endif

						for (int f = 0; f < numberOfFlows; f++){

#ifdef USE_COLLISION
							int flowRetries = numberOfRetries[simulationConflictNodeIndex(linkIndexBase, f, 0)]; //Expected Retries
							tmp = 1 - sqrt(getLinkSuccessProb(graph, (long) arrayGet(arrayGet(paths, f), 0), (long) arrayGet(arrayGet(paths, f), 1)));
							double deliveryProb = (1 - tmp * tmp * tmp * tmp);

							double deliveredPostCollisionAndErrors = meanSentPerFlow[f] * flowRetries * (1 - collisionProbPerFlow[f]) * deliveryProb;

							
							meanDeliveryPerFlow[f] = deliveredPostCollisionAndErrors;
							r->meanIntervalPerFlow[f] = meanTime / meanDeliveryPerFlow[f];
#endif

							//r->meanIntervalPerFlow[f] /= correctionFactors[f];
							// r->packetsLossPerFlow[f] = 100 * (1 - (correctionFactors[f] * meanDeliveryPerFlow[f]) / meanSentPerFlow[f]);
							r->packetsLossPerFlow[f] = 100 * (1 - (meanDeliveryPerFlow[f] / meanSentPerFlow[f]));	
							r->delayFlows[f] = meanDelayFlows[f] / meanDeliveryPerFlow[f];	

							//printf("Flow: %d - Mean Delivery: %f - Mean Interval: %f\n", f, meanDeliveryPerFlow[f], r->meanIntervalPerFlow[f]);
							//printf("Flow: %d - Mean Delivery: %ld - Mean Interval: %ld\n", f, (long) arrayGet(meanDeliveryPerFlow, f), (long) arrayGet(meanIntervalPerFlow, f));
						}
						r->isOptimal = 0;
						//printf("#States=%d ", numberOfStates);
						break ;
					}

					/*
					if (lookAhead > maxDeliveredPerFlow || (oldMeanInterval / meanInterval > 0.99 && oldMeanInterval / meanInterval < 1.01)) {
printf("Search for cycle timed-out\n");
printf("meanInterval = %f\n", meanInterval);
						break ;
					}
					*/
				}

				//oldMeanInterval = meanInterval;
				for (int j = 0; j < numberOfFlows; j++) oldMeanIntervalPerFlow[j] = r->meanIntervalPerFlow[j];

			}
//#endif
		} else {

			if (targetTime <= time) {
				// printf("Found perfect solution. Cicle between %lu and %lu\n", stateGetCurrentTime(oldState), time);
				r->isOptimal = 1;
				if (deliveredPackets) {

#ifdef USE_COLLISION
					collisionProbPerFlow = getCollisionProbability(graph, paths, permanentNodeAirTime, nodeTransmittingSince, nodeBusySince, permanentNodeBusyTime, time);
#endif
					for (int f = 0; f < numberOfFlows; f++){ 
						double deliveredPacketsFlowsBetweenStates = (((long) arrayGet(permanentDeliveredPacketsFlows,f)) / (float) GRAPH_MULTIPLIER) - (((long) arrayGet(stateGetDeliveredPacketsFlows(oldState),f)) / (float) GRAPH_MULTIPLIER);
						long sentPacketsFlowsBetweenStates = (long) (arrayGet(permanentSentPacketsFlows,f) - arrayGet(stateGetSentPacketsFlows(oldState),f));

#ifdef USE_COLLISION
						int flowRetries = numberOfRetries[simulationConflictNodeIndex(linkIndexBase, f, 0)]; //Expected Retries
						tmp = 1 - sqrt(getLinkSuccessProb(graph, (long) arrayGet(arrayGet(paths, f), 0), (long) arrayGet(arrayGet(paths, f), 1)));
						double deliveryProb = (1 - tmp * tmp * tmp * tmp);

						//printf("Flow %d Retries=%d DeliveryProb=%f\n", f, flowRetries, deliveryProb);
						
						double deliveredPostCollisionAndErrors = sentPacketsFlowsBetweenStates * flowRetries * (1 - collisionProbPerFlow[f]) * deliveryProb;
							
						//printf("Flow %d - Sent=%ld Delivered (Old)=%.2lf Delivered (No Collision)=%.2lf Delivered (With Collision)=%.2lf\n", f, sentPacketsFlowsBetweenStates, deliveredPacketsFlowsBetweenStates, sentPacketsFlowsBetweenStates * flowRetries * deliveryProb, deliveredPostCollisionAndErrors);
						deliveredPacketsFlowsBetweenStates = deliveredPostCollisionAndErrors;

#endif

						//printf("lossPacketsFlowsBetweenStates = %d ,  deliveredPacketsFlowsBetweenStates = %f\n", lossPacketsFlowsBetweenStates, deliveredPacketsFlowsBetweenStates);
						//printf("Flow %d, deliveredPacketsFlowsBetweenStates = %.0f\n", f, deliveredPacketsFlowsBetweenStates);
						//printf("Flow %d:\n", f);
						if (deliveredPacketsFlowsBetweenStates != 0){

							float timeBetweenStates = ((float) (time - stateGetCurrentTime(oldState)));

							r->meanIntervalPerFlow[f] = timeBetweenStates / deliveredPacketsFlowsBetweenStates;
							r->packetsLossPerFlow[f] = 100 * (1 - deliveredPacketsFlowsBetweenStates / sentPacketsFlowsBetweenStates);
							r->delayFlows[f] = ((long) delayFlows - ((long) arrayGet(stateGetDelayFlows(oldState),f))) / deliveredPacketsFlowsBetweenStates;
							//long d = ((long) delayFlows - ((long) arrayGet(stateGetDelayFlows(oldState),f))) / deliveredPacketsFlowsBetweenStates;

							//printf("Current STATE Time: %f\n", (float) stateGetCurrentTime(state));
							//printf("Last saved STATE Time: %f\n", (float) stateGetCurrentTime(oldState));

							r->optimal->packetSentBetweenStates[f] = sentPacketsFlowsBetweenStates;
							r->optimal->packetDeliveredBetweenStates[f] = deliveredPacketsFlowsBetweenStates;
							r->optimal->timeBetweenStates[f] = timeBetweenStates;

							//printf(">>>> MeanIntervalPerFlow = %f\n", r->meanIntervalPerFlow[f]);

							//printf(">>>> SentPacketsFlowsBetweenStates = %ld (%ld-%ld)\n", sentPacketsFlowsBetweenStates, (long) arrayGet(permanentSentPacketsFlows,f), (long) arrayGet(stateGetSentPacketsFlows(oldState),f));
							//printf(">>>> DeliveredPacketsFlowsBetweenStates = %.4f (%.4f-%.4f)\n", deliveredPacketsFlowsBetweenStates, (((long) arrayGet(permanentDeliveredPacketsFlows,f)) / (float) GRAPH_MULTIPLIER) , (((long) arrayGet(stateGetDeliveredPacketsFlows(oldState),f)) / (float) GRAPH_MULTIPLIER));
							//printf(">>>> TimeBetweenStates = %.0f (%.0f - %.0f)\n", timeBetweenStates, (float) time, (float) stateGetCurrentTime(oldState));
						} else {
						    r->meanIntervalPerFlow[f] = TIME_INFINITY;
							r->packetsLossPerFlow[f] = 100; // None delivered, All packets lost.
							r->delayFlows[f] = 0;
						}
						
//printf("meanIntervalFlow = %f\n", r->meanIntervalFlow[f]);
//printf("meanIntervalFlowPermanent = %f\n",(float) (time/correctionFactors[f]/(long)arrayGet(permanentDeliveredPacketsFlows, f)));
			
					}

					/*
					printf("DeliveredPackets: new = %f old = %f\n", deliveredPackets, stateGetDeliveredPackets(oldState));
					double deliveredPacketsBetweenStates = ((float) (deliveredPackets - stateGetDeliveredPackets(oldState)));
					if (deliveredPacketsBetweenStates != 0)
						meanInterval = ((float) (time - stateGetCurrentTime(oldState))) / deliveredPacketsBetweenStates;
					else {

							meanInterval = TIME_INFINITY;
					}
					*/
//printf("DeliveredPackets = %f, deliveredPacketsBetweenStates = %f\n", deliveredPackets, deliveredPacketsBetweenStates);
				}
				//else 
				//	meanInterval = TIME_INFINITY;
				stateFree(state);
				free(state);
				stateFree(oldState);
				free(oldState);

//printf("DeliveredPackets = %f\n", deliveredPackets);
//printf("meanInterval = %f\n", meanInterval);

				//printf("#States=%d ", numberOfStates);
				break ;
			}
			else {

				stateFree(state);
				free(state);
			}
		}

	}

	for (i = 0; i < graphSize(graph); i++) {

		if ((packet = arrayGet(backoff, i)) == NULL) continue ;

		free(packet);
	}

	free(deliveredPacketsPerFlow);
	free(oldDeliveredPacketsPerFlow);
	free(meanDeliveryPerFlow);
	free(oldMeanIntervalPerFlow);
	free(meanSentPerFlow);
	free(oldSentPacketsPerFlow);
	free(meanDelayFlows);
	free(oldDelayFlows);
	
#ifdef USE_COLLISION
	arrayFree(permanentNodeAirTime);
	free(permanentNodeAirTime);
	arrayFree(permanentNodeBusyTime);
	free(permanentNodeBusyTime);
	arrayFree(nodeTransmittingSince);
	free(nodeTransmittingSince);
	arrayFree(nodeBusySince);
	free(nodeBusySince);
	arrayFree(nodeIsBusy);
	free(nodeIsBusy);
	free(collisionProbPerFlow);
#endif

	for (i = 0; i < nodeNumber; i++){
		if(arrayGet(isNodeAReceiver,i)){
			listFree(transmitterNodes[i].nodes);
			free(transmitterNodes[i].nodes);
		}
	}

	free(nodesTransmissions);
	free(powerRXByNode);
	free(transmitterNodes);
	arrayFree(isNodeAReceiver);
	free(isNodeAReceiver);

	arrayFree(permanentDeliveredPacketsFlows);
	free(permanentDeliveredPacketsFlows);
	arrayFree(permanentSentPacketsFlows);
	free(permanentSentPacketsFlows);

	arrayFree(delayFlows);
	free(delayFlows);
	arrayFree(idPacketFlows);
	free(idPacketFlows);
	arrayFree(scheduleFlowTime);
	free(scheduleFlowTime);

	free(backoffUnit);
	free(numberOfRetries);
	arrayFree(backoff);
	free(backoff);
	arrayFree(deliveredPacketsFlows);
	free(deliveredPacketsFlows);
	arrayFree(blockedLinks);
	free(blockedLinks);
	arrayFree(priorityBlockedNodes);
	free(priorityBlockedNodes);
	arrayFree(priorityBlockedLinks);
	free(priorityBlockedLinks);
	free(linkIndexBase);
	stateStorageFreeWithData(stateStorage);
	free(stateStorage);
	graphFree(conflict);
	free(conflict);
	queuesFree(queues);
	free(queues);
	listFree(waitingNodes);
	free(waitingNodes);
	listFree(onTransmissionPackets);
	free(onTransmissionPackets);
	free(airTime);
//printf("Leaving at %lu and returning %.2f\n", times(NULL), meanInterval);
//printf("We had %u packets at %llu and %u packets at %llu\n", stateGetDeliveredPackets(oldState), stateGetCurrentTime(oldState), stateGetDeliveredPackets(state), stateGetCurrentTime(state));

	/*
	 * Return the average interval.
	 */
	return(r);
}

t_return * simulationSimulateLight_correct(t_graph * graph, t_array * paths, t_array * flowTimes, t_array * frameTxDurations) {

	int * linkIndexBase;
	t_graph * conflict;
	t_array * path;
	t_array * backoff;
	t_list * neighbors;
	t_list * waitingNodes, * onTransmissionPackets;
	t_array * blockedLinks, * priorityBlockedLinks, * priorityBlockedNodes;
	t_packet * newPacket, * packet, * otherPacket;
	t_array * deliveredPacketsFlows;
	t_weight time, delta, oldDelta;
	int i, j, k;
	int * link;
	double deliveredPackets;
	int numberOfFlows;
	long node, lastNode, node2;
	int * nodep;
	t_queues * queues;
	double tmp;
	int maxFlowsPerNode = 0;
	t_array * flowsPerNode;
	//float slotTime = 0.00002; //20us
	float slotTime = 0.000009; //9us
	//float txTime = frameTxDuration; //12ms
	//float txTime = 0.012; //12ms
	t_weight * airTime;
	double * backoffUnit;
	unsigned char * numberOfRetries;
	int numberOfLinks = 0;
	//double successProb1, successProb2;

	t_list * activeNodes;
	t_array * scheduleFlowTime;
	int scheduleTime;
	t_array * idPacketFlows, * delayFlows;
	t_array * permanentDeliveredPacketsFlows, * permanentSentPacketsFlows;
	int flowStarved = 0;

	int numberOfCycles = 0;
	int cyclesLimit = 1;

	t_weight timeLimit = TIME_INFINITY;
	int limitInSeconds = 10;
	timeLimit = (unsigned long) ((GRAPH_MULTIPLIER * limitInSeconds) / ((long) arrayGet(frameTxDurations,0) / (double) 1000000)); //Divided by 10^6 to convert microseconds to seconds
	//printf("Time limit is: %ld\n", timeLimit);
	
	t_return * r;

	float * deliveredPacketsPerFlow,  * meanDeliveryPerFlow, * meanSentPerFlow, * meanDelayFlows;
		// * oldDeliveredPacketsPerFlow, * oldMeanIntervalPerFlow,  * oldSentPacketsPerFlow,  * oldDelayFlows;
	//float * meanIntervalPerFlow;

	numberOfFlows = arrayLength(paths);

	scheduleFlowTime = arrayNew(numberOfFlows);

	deliveredPacketsFlows = arrayNew(numberOfFlows);
	for (i = 0; i < numberOfFlows; i++) arraySet(deliveredPacketsFlows, i, 0);

	idPacketFlows = arrayNew(numberOfFlows);
	for (i = 0; i < numberOfFlows; i++) arraySet(idPacketFlows, i, 0);

	permanentDeliveredPacketsFlows = arrayNew(numberOfFlows);
	for (i = 0; i < numberOfFlows; i++) arraySet(permanentDeliveredPacketsFlows, i, 0);
	
	delayFlows = arrayNew(numberOfFlows);
	for (i = 0; i < numberOfFlows; i++) arraySet(delayFlows, i, 0);
	
	permanentSentPacketsFlows = arrayNew(numberOfFlows);
	for (i = 0; i < numberOfFlows; i++) arraySet(permanentSentPacketsFlows, i, 0);

	int nodeNumber = graphSize(graph);

#ifdef USE_COLLISION
	t_array * permanentNodeAirTime, * permanentNodeBusyTime, * nodeTransmittingSince, * nodeBusySince, * nodeIsBusy;
	float * collisionProbPerFlow;

	nodeTransmittingSince = arrayNew(nodeNumber);
	for (i = 0; i < nodeNumber; i++) arraySet(nodeTransmittingSince, i, (void *) (long) -1);

	permanentNodeAirTime = arrayNew(nodeNumber);
	for (i = 0; i < nodeNumber; i++) arraySet(permanentNodeAirTime, i, 0);

	permanentNodeBusyTime = arrayNew(nodeNumber);
	for (i = 0; i < nodeNumber; i++) arraySet(permanentNodeBusyTime, i, 0);

	nodeBusySince = arrayNew(nodeNumber);
	for (i = 0; i < nodeNumber; i++) arraySet(nodeBusySince, i, (void *) (long) -1);

	nodeIsBusy = arrayNew(nodeNumber);
	for (i = 0; i < nodeNumber; i++) arraySet(nodeIsBusy, i, 0);
#endif

	double * powerRXByNode;
	MALLOC(powerRXByNode, sizeof(double) * nodeNumber);
	for (i = 0; i < nodeNumber; i++) powerRXByNode[i] = dbmToW(NOISE); //Power received by each node (APs), initialized with Noise

	t_array * isNodeAReceiver;
	isNodeAReceiver = arrayNew(nodeNumber);
	for (i = 0; i < nodeNumber; i++) arraySet(isNodeAReceiver, i, 0);

	t_transmission * nodesTransmissions;
	MALLOC(nodesTransmissions, sizeof(t_transmission) * nodeNumber);
	memset(nodesTransmissions, 0, nodeNumber * sizeof(t_transmission));

	MALLOC(deliveredPacketsPerFlow, sizeof(float) * numberOfFlows);
	MALLOC(meanDeliveryPerFlow, sizeof(float) * numberOfFlows);
	//MALLOC(meanIntervalPerFlow, sizeof(float) * numberOfFlows);
	//MALLOC(oldMeanIntervalPerFlow, sizeof(float) * numberOfFlows);
	
	MALLOC(meanSentPerFlow, sizeof(float) * numberOfFlows);
	//MALLOC(oldSentPacketsPerFlow, sizeof(float) * numberOfFlows);
	
	MALLOC(meanDelayFlows, sizeof(float) * numberOfFlows);
	//MALLOC(oldDelayFlows, sizeof(float) * numberOfFlows);

	
	for (i = 0; i < numberOfFlows; i++){
		deliveredPacketsPerFlow[i] = 0.0f;
		//oldDeliveredPacketsPerFlow[i] = 0.0f;
		meanDeliveryPerFlow[i] = 0.0f;
		//meanIntervalPerFlow[j] = 0.0f;
		//oldMeanIntervalPerFlow[i] = 0.0f;
		meanSentPerFlow[i] = 0.0f;
		//oldSentPacketsPerFlow[i] = 0.0f;
		meanDelayFlows[i] = 0.0f;
		//oldDelayFlows[i] = 0.0f;
	}
	

	flowsPerNode = arrayNew(graphSize(graph));
	arrayClear(flowsPerNode);
	for (i = 0; i < numberOfFlows; i++) {
		//printf("Flow %d - FlowTime=%d FrameTxDuration=%d us\n" , i, (int) arrayGet(flowTimes, i), (int) arrayGet(frameTxDurations, i));
		arraySet(scheduleFlowTime,i,arrayGet(flowTimes, i));

		node = (long) arrayGet(arrayGet(paths, i), 0);
		arrayInc(flowsPerNode, node);
		if ((long) arrayGet(flowsPerNode, node) > maxFlowsPerNode) maxFlowsPerNode = (long) arrayGet(flowsPerNode, node);

		numberOfLinks += (arrayLength(arrayGet(paths, i)) - 1);
	}

	arrayFree(flowsPerNode);
	free(flowsPerNode);

	MALLOC(airTime, sizeof(t_weight) * numberOfLinks);
	MALLOC(numberOfRetries, sizeof(unsigned char) * numberOfLinks);
	MALLOC(backoffUnit, sizeof(double) * numberOfLinks);
	k = 0;
	for (i = 0; i < numberOfFlows; i++) {

		for (j = 1; j < arrayLength(arrayGet(paths, i)); j++) {

			lastNode = (long) arrayGet(arrayGet(paths, i), j - 1);
			node = (long) arrayGet(arrayGet(paths, i), j);
			tmp = getLinkSuccessProb(graph, lastNode, node);
			airTime[k] = GRAPH_MULTIPLIER * ((tmp * (1 + (1-tmp) * (2 + (1-tmp) * 3))) + 4 * (1-tmp) * (1-tmp) * (1-tmp));
			numberOfRetries[k] = round((double) airTime[k] / (double) GRAPH_MULTIPLIER);
			// backoffUnit[k] = ((tmp * (15.5 + (1-tmp) * (47 + (1-tmp) * 110.5))) + 238 * (1-tmp) * (1-tmp) * (1-tmp)); //802.11b
			backoffUnit[k] = ((tmp * (7.5 + (1-tmp) * (23 + (1-tmp) * 54.5))) + 118 * (1-tmp) * (1-tmp) * (1-tmp)); //802.11g
			backoffUnit[k] /= ((1 << numberOfRetries[k]) - 1);
			airTime[k] /= numberOfRetries[k];
//			airTime[k] = GRAPH_MULTIPLIER;
//printf("Airtime = %lu, numberOfRetries = %hhu, backoffUnit = %f, tmp = %f\n", airTime[k], numberOfRetries[k], backoffUnit[k], tmp);
			k++;
		}
	}

	backoff = arrayNew(graphSize(graph));
	arrayClear(backoff);


	for (i = 0; i < numberOfFlows; i++) {
		for (j = 1; j < arrayLength(arrayGet(paths, i)); j++) {
			int nodeId = (long) arrayGet(arrayGet(paths, i), j);
			arraySet(isNodeAReceiver, nodeId, (void *) (long) 1);
		}
	}


	t_transmitters * transmitterNodes;
	
	MALLOC(transmitterNodes, sizeof(t_transmitters) * nodeNumber);
	memset(transmitterNodes, 0, nodeNumber * sizeof(t_transmitters));
	for (i = 0; i < nodeNumber; i++){
		nodesTransmissions[i].ongoing = 0;
		if(arrayGet(isNodeAReceiver,i)){
			transmitterNodes[i].nodes = listNew();
		}
	}

	/*
	 * Compute conflict graph for the input paths.
	 */
	MALLOC(linkIndexBase, sizeof(int) * numberOfFlows);
	conflict = simulationConflictGraph(graph, paths, linkIndexBase);
//graphPrint(conflict);
	/*
	 * Allocate queueing information.
	 */
	queues = queuesNew(graphSize(graph), 2 * maxFlowsPerNode);
	queuesAddPaths(queues, paths);
	activeNodes = queuesActiveNodes(queues);

	/*
	 * We'll keep an updated state of the links which 
	 * are currently blocked.
	 */
	blockedLinks = arrayNew(graphSize(conflict));
	priorityBlockedLinks = arrayNew(graphSize(conflict));
	priorityBlockedNodes = arrayNew(graphSize(graph));
	arrayClear(blockedLinks);

	/*
	 * We'll keep track of the time here.
	 */
	time = 0.0;

	/*
	 * We also keep track of 'delta', the interval
	 * until the next event. Since we don't know
	 * the value beforehand, we must computed.
	 */
	delta = TIME_INFINITY;

	/*
	 * Finally, we keep track of the number of
	 * delivered packets.
	 */
	deliveredPackets = 0;

	/*
	 * We'll have a list for nodes waiting to 
	 * transmit and a list for packets on transmission.
	 */
	waitingNodes = listNew();
	onTransmissionPackets = listNew();

	/* Return */
	MALLOC(r, sizeof(t_return));
	MALLOC(r->meanIntervalPerFlow, sizeof(float) * numberOfFlows);
	MALLOC(r->packetsLossPerFlow, sizeof(float) * numberOfFlows);
	MALLOC(r->delayFlows, sizeof(float) * numberOfFlows);

	MALLOC(r->optimal, sizeof(t_optimal_cycle));
	MALLOC(r->optimal->packetDeliveredBetweenStates, sizeof(float) * numberOfFlows);
	MALLOC(r->optimal->packetSentBetweenStates, sizeof(float) * numberOfFlows);
	MALLOC(r->optimal->timeBetweenStates, sizeof(float) * numberOfFlows);
	/*
	 * Initialization: iterate through all flows and put
	 * their first packets either on transmission, on backoff
	 * or on buffer.
	 */
	for (i = 0; i < numberOfFlows; i++) {

		path = arrayGet(paths, i);

		MALLOC(newPacket, sizeof(t_packet));
		arrayInc(idPacketFlows, i);
		newPacket->id = (long) arrayGet(idPacketFlows, i);
		newPacket->initialTime = time;
		newPacket->flow = i;
#ifdef USE_INTERFERENCE
				newPacket->deliveryProbability = 0.0;
#else
				newPacket->deliveryProbability = 1.0;
#endif

		/*
		 * Is the necessary link blocked?
		 */
		if (arrayGet(blockedLinks, simulationConflictNodeIndex(linkIndexBase, i, 0))) {

			/*
			 * Yes, packet stays in hop 0.
			 */
			newPacket->currentHop = 0;

			/*
			 * In this first set of transmissions, we do not simulate
			 * the backoff because all nodes would have their backoff
			 * couters at the same time. Hence, we skip this useless
			 * step and go ahead transmitting packets. Nevertheless,
			 * a node may not be able to transmit a packet right away
			 * because of another previously scheduled conflicting packet.
			 * In this case, the packet to be transmitted must be kept 
			 * on the transmitters buffer for another opportunity. There
			 * are two distinct scenarios that can lead to this situation:
			 * In the most probable scenario, we'll keep this blocked packet 
			 * in the backoff buffer of the node (i.e., we assume it was in the
			 * backoff buffer, the backoff counter has reached zero and now 
			 * the node must wait for an opportunity to transmit). However, 
			 * in case of multiple flows rooted at the same node, this spot (the 
			 * backoff buffer) might already be occupied. In this case, 
			 * we leave the packet at the node's regular buffer.
			 */
			if (arrayGet(backoff, (long) arrayGet(path, 0))) {

				/*
				 * Case 1: backoff buffer is already taken.
				 * Add the packet to the node's queue.
				 */
				queuesAddPacket(queues, newPacket, (long) arrayGet(path, 0));
			}
			else {

				newPacket->retries = 0;
				newPacket->maxRetries = numberOfRetries[simulationConflictNodeIndex(linkIndexBase, newPacket->flow, newPacket->currentHop)];
				newPacket->ETA = 0; // First backoff is already done.
				newPacket->waitingSince = 0;
				arraySet(backoff, (long) arrayGet(path, 0), newPacket);
				listAdd(waitingNodes, (void *) (((long) arrayGet(path, 0)) + 1));
			}
		}
		else {

			/*
			 * No, it is transmitted. We code that
			 * by saying the packet is in the -1 hop.
			 */
			newPacket->currentHop = -1;
//printf("Acessing pos %d with value %lu\n", simulationConflictNodeIndex(linkIndexBase, i, 0), airTime[simulationConflictNodeIndex(linkIndexBase, i, 0)]);
			newPacket->ETA = airTime[simulationConflictNodeIndex(linkIndexBase, i, 0)];
#ifndef USE_INTERFERENCE
			tmp = 1 - sqrt(getLinkSuccessProb(graph, (long) arrayGet(path, 0), (long) arrayGet(path, 1)));
			newPacket->deliveryProbability *= (1 - tmp * tmp * tmp * tmp);
#endif
			/*
			 * Fill also information regarding the backoff.
			 */
			newPacket->retries = 0;
			newPacket->maxRetries = numberOfRetries[simulationConflictNodeIndex(linkIndexBase, i, 0)];
			arraySet(backoff, (long) arrayGet(path, 0), newPacket);

			/*
			 * Update delta, if necessary.
			 */

			if (delta > newPacket->ETA) {
				delta = newPacket->ETA;
			}

			/*
			 * Block links.
			 */
			neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, i, 0));
			for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

				arrayInc(blockedLinks, * link);
			}

			int nodeId = (long) arrayGet(arrayGet(paths, i), 0);

#ifdef USE_COLLISION
			//printf("Node %d transmitting blocking nodes: ", nodeId);
			neighbors = graphGetNeighbors(graph, nodeId); //Transmittion directly blocked! (Different from conflict graph!)
			for (nodep = listBegin(neighbors); nodep; nodep = listNext(neighbors)) {
				if(graphCheckLinkConflict(graph, nodeId, * nodep)){
					//printf("%d, ", * nodep);
					if((long) arrayGet(nodeIsBusy, * nodep) == 0){ //If the node is the first to block nodep, count the initial blockage time.
						arraySet(nodeBusySince, * nodep, (void *) (long) time);
					}
					arrayInc(nodeIsBusy, * nodep);
				}
			}
			//printf("\n");
#endif

			/*
			 * Also add it to the onTransmissionPackets list,
			 * so that we know this packet is disputing
			 * the wireless medium.
			 */
			listAdd(onTransmissionPackets, newPacket);

#ifdef USE_COLLISION
			//printf("Node %d transmitting since: %ld\n", nodeId, time);
			arraySet(nodeTransmittingSince, nodeId, (void *) (long) time);
#endif

			int receiver_node = (long) arrayGet(arrayGet(paths, i), 1);
			//printf("Receiver is Node %d\n",receiver_node);

			//setTransmissionStart(graph, nodeId, receiver_node, newPacket->flow, frameTxDurations, isNodeAReceiver, nodesTransmissions, transmitterNodes, powerRXByNode, time);
			setTransmissionStart(graph, nodeId, receiver_node, newPacket->flow, newPacket->ETA, isNodeAReceiver, nodesTransmissions, transmitterNodes, powerRXByNode, time);

			//queuesAddPacket(queues, newPacket, (long) arrayGet(arrayGet(paths, newPacket->flow), 0));
			//stateAddBuffer(state, simulationConflictNodeIndex(linkIndexBase, newPacket->flow, newPacket->currentHop));
			
		}
	}

	/*
	 * Main loop:
	 * 0) Update backoff counters.
	 * 1) Loop through the packets of the onTransmissionPackets,
	 * updating the remaining transmission time and updating delta.
	 * If the new ETA is 0, handle the packet arrival.
	 * 2) Loop through the waitingNodes list trying to 
	 * transmit each packet and (possibly) updating delta.
	 */
	while(1) {

		arrayClear(priorityBlockedLinks);
		arrayClear(priorityBlockedNodes);

		/*
		 * Update time variables.
		 */
		time += delta;
		oldDelta = delta;
		delta = TIME_INFINITY;
		// printf("Simulation time: %ld\n",time);
		/*
		 * Update backoffs.
		 */
		for (node = (long) listBegin(activeNodes); node; node = (long) listNext(activeNodes)) {

			node--;

			if ((packet = arrayGet(backoff, node)) == NULL) continue ;

			/*
			 * The packet in the backoff buffer can be under transmission.
			 * We ignore those.
			 */
			if (packet->currentHop < 0) continue ;

			if (packet->ETA <= 0) continue ;

			/*
			 * See if any of the ongoing transmissions affects 
			 * the backoff counter (prevents it from decreasing).
			 */

			for (otherPacket = listBegin(onTransmissionPackets); otherPacket; otherPacket = listNext(onTransmissionPackets)) {

				node2 = (long) arrayGet(arrayGet(paths, otherPacket->flow), -otherPacket->currentHop - 1);

				//printf(">>>> N1: %d, N2: %d, GRAPH COST: %d, CONFLICT LIMIAR: %f\n", node, node2, graphGetCost(graph, node, node2), CONFLICT_LIMIAR);
				
				if (graphCheckLinkConflict(graph, node, node2)) {
					//printf("%d <-> %d CONFLICTS!\n", node, node2);
					break;
				} 
			}

			if (!otherPacket) {

				/*
				 * No neighbor was transmitting.
				 * Backoff counter is decreased.
				 */

				//printf("Decreasing backoff of node %d\n", node);

				packet->ETA -= oldDelta;
			}
		}

		/*
		 * Update status of the packets being transmitted.
		 */

		for (packet = listBegin(onTransmissionPackets); packet; packet = listNext(onTransmissionPackets)) {

			packet->ETA -= oldDelta;

			if (packet->ETA <= 0) {

				if (packet->ETA < 0){
					printf("Error: Packet transmission ended, but ETA is negative! %ld\n", packet->ETA);
					exit(1);
				}

				/*
				 * This packet has just arrived at its
				 * next hop. Fix the fields.
				 */
				packet->currentHop *= -1;

//printf("At time %ld, Packet just arrived at hop %d for flow %d with probability %f\n", time, packet->currentHop, packet->flow, packet->deliveryProbability);
				/*
				 * Unblock (or at least decrease its
				 * contribution) the links previous
				 * blocked.
				 */
				neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop - 1));
				for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

					arrayDec(blockedLinks, * link);
				}

				/*
				 * Remove the packet from the onTransmissionPackets list.
				 */
				listDelCurrent(onTransmissionPackets);

				int nodeId = (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop - 1);

				//printf("Node %d finished transmission at: %ld\n", nodeId, time);

#ifdef USE_COLLISION
				neighbors = graphGetNeighbors(graph, nodeId);
				//printf("Node %d TX END unblocking nodes: ", nodeId);
				for (nodep = listBegin(neighbors); nodep; nodep = listNext(neighbors)) {
					if(graphCheckLinkConflict(graph, nodeId, * nodep)){
						//printf("%d, ", * nodep);
						arrayDec(nodeIsBusy, * nodep);
						if((long) arrayGet(nodeIsBusy, * nodep) == 0){ //The nodep is not blocked by any other node.
							int nodeBusyTime = (long) time - (long) arrayGet(nodeBusySince, * nodep);
							if (nodeBusyTime < 0){
								printf("Error! Node Idle Time Negative!");
								exit(0);
							}
							arraySet(permanentNodeBusyTime, * nodep, nodeBusyTime + arrayGet(permanentNodeBusyTime, * nodep));
							arraySet(nodeBusySince, * nodep, (void *) (long) -1);
							//printf("Node %d is not idle anymore. IdleTime: %ld (Total:%ld)\n", * nodep, nodeBusyTime, arrayGet(permanentNodeIdleTime, * nodep));
						}
					}
				}
				//printf("\n");
#endif
				
#ifdef USE_COLLISION			
				int txSince = (long) arrayGet(nodeTransmittingSince, nodeId);
				int packetAirTime = time - txSince;

				arraySet(nodeTransmittingSince, nodeId, (void *) (long) -1);
				if (packetAirTime < 0){
					printf("Error! Packet Airtime Negative!");
					exit(0);
				}
				if(packetAirTime + (long) arrayGet(permanentNodeAirTime, nodeId) > time){
					printf("Error! Packet Airtime is greater than simulation time!!");
					exit(0);
				}
				arraySet(permanentNodeAirTime, nodeId, (void *) (long) (packetAirTime + (long) arrayGet(permanentNodeAirTime, nodeId)));
				//printf("Node %d Packet Airtime: %d (Total: %d)\n", nodeId, packetAirTime, (int) arrayGet(permanentNodeAirTime, nodeId));
#endif

				int receiver_node = (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop);
				//printf("Receiver is Node %d\n",receiver_node);
				setTransmissionEnd(graph, nodeId, receiver_node, packet->flow, flowTimes, isNodeAReceiver, nodesTransmissions, transmitterNodes, powerRXByNode, time);
				packet->deliveryProbability = packet->deliveryProbability + (1 - packet->deliveryProbability) * nodesTransmissions[nodeId].successRate;

				/*
				 * But did the packet really arrive, or do we need more
				 * retransmissions?
				 */
				//printf("Flow %d Packet MAX Retries: %d\n",packet->flow, packet->maxRetries);
				if (++packet->retries < packet->maxRetries) {

					/*
					 * We need more retries. Put the packet 
					 * back on the source node's backoff buffer.
					 * We do this by decreasing currentHop and
					 * reseting the backoff counter.
					 */

					packet->currentHop--;
//					packet->ETA = (((32 * (1 << packet->retries) - 1) / 2.0) * slotTime / txTime) * GRAPH_MULTIPLIER;
					packet->ETA = ((backoffUnit[simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop)] * 
							(1 << packet->retries)) * slotTime / ((long) arrayGet(frameTxDurations,packet->flow)/1000000.0)) * GRAPH_MULTIPLIER;
					packet->waitingSince = time;

					listAdd(waitingNodes, (void *) (((long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop)) + 1));

				}
				else {

					/*
					 * This transmission is definetly done. We have
					 * to place the next packet on the backoff buffer 
					 * of the source node (if one exists).
					 */

					node = (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop - 1);
					if (queuesSize(queues, node) > 0) {

						otherPacket = queuesFirst(queues, node);
						queuesDelPacket(queues, otherPacket, node);
						arraySet(backoff, node, otherPacket);

//						otherPacket->ETA = 0.025833333 * GRAPH_MULTIPLIER; // First backoff: 15.5 slots.
						otherPacket->ETA = (backoffUnit[simulationConflictNodeIndex(linkIndexBase, otherPacket->flow, otherPacket->currentHop)] * 
								slotTime / ((long) arrayGet(frameTxDurations,otherPacket->flow)/1000000.0)) * GRAPH_MULTIPLIER; // First backoff.
						otherPacket->waitingSince = time;
						otherPacket->retries = 0;
						otherPacket->maxRetries = numberOfRetries[simulationConflictNodeIndex(linkIndexBase, otherPacket->flow, otherPacket->currentHop)];
						listAdd(waitingNodes, (void *) (((long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop - 1)) + 1));

					}
					else {

						arraySet(backoff, node, NULL);
					}

					/*
					 * Has the packet arrived in its final
					 * destination?
					 */
					if (packet->currentHop == arrayLength(arrayGet(paths, packet->flow)) - 1) {

						/*
						 * Yes. Update the number of delivered packets and
						 * free the packet.
						 */
						//arrayInc(permanentDeliveredPacketsFlows, packet->flow);

						arraySet(permanentDeliveredPacketsFlows, packet->flow, (void *) ((long) (packet->deliveryProbability * GRAPH_MULTIPLIER) + (long) arrayGet(permanentDeliveredPacketsFlows, packet->flow)));
						//printf("Packet of Flow %d delivered with probability %f. (Total Delivered:%f)\n", packet->flow, packet->deliveryProbability, ((long) arrayGet(permanentDeliveredPacketsFlows, packet->flow)) / (float) GRAPH_MULTIPLIER);

						//printf("Packet Flow %d ID=%d", packet->flow, packet->id);
						arrayInc(permanentSentPacketsFlows, packet->flow);
						//printf("Packet of Flow %d sent. (Total Sent:%ld)\n",packet->flow, arrayGet(permanentSentPacketsFlows, packet->flow));
						//printf("DELAY FLOW %d: %ld",packet->flow, (long) arrayGet(delayFlows, packet->flow));

						//arraySet(delayFlows, packet->flow, (long) arrayGet(delayFlows, packet->flow) + (time - packet->initialTime));
						
						//printf("DELAY FLOW AFTER %d:  %ld",packet->flow, (long) arrayGet(delayFlows, packet->flow));
						arrayInc(deliveredPacketsFlows, packet->flow);

						deliveredPackets += packet->deliveryProbability;
						deliveredPacketsPerFlow[packet->flow] = packet->deliveryProbability + deliveredPacketsPerFlow[packet->flow];

						//printf("time %ld: Packet just delivered for flow %d\n", time, packet->flow);
				//		printf("Packet just delivered for flow %d: %f vs. %f\n", packet->flow, packet->deliveryProbability, deliveredPacketsPerFlow[packet->flow]);
						free(packet);
					}
					else {

						/*
						 * Add the packet to the node's queue. Then, if the node
						 * is not currently performing a backoff, take the
						 * first packet on the queue and start the backoff procedure. 
						 */
						queuesAddPacket(queues, packet, (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop));
						if (!arrayGet(backoff, (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop))) {

							otherPacket = queuesFirst(queues, (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop));
							queuesDelPacket(queues, otherPacket, (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop));
							arraySet(backoff, (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop), otherPacket);

							/* 
							 * Fill data regarding backoff.
							 */
//							otherPacket->ETA = 0.025833333 * GRAPH_MULTIPLIER; // First backoff: 15.5 slots.
							otherPacket->ETA = (backoffUnit[simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop)] 
									* slotTime / ((long) arrayGet(frameTxDurations,packet->flow)/1000000.0)) * GRAPH_MULTIPLIER; // First backoff.
							otherPacket->waitingSince = time;
							otherPacket->retries = 0;
							otherPacket->maxRetries = numberOfRetries[simulationConflictNodeIndex(linkIndexBase, otherPacket->flow, otherPacket->currentHop)];

							listAdd(waitingNodes, (void *) (((long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop)) + 1));
						}
					}
				}
			}
			else {

				/*
				 * This packet continues to be transmited.
				 * Update delta, if necessary.
				 */
				if (delta > packet->ETA) {

					delta = packet->ETA;
				}

			}
		}


		/* Schedule */	
		// printf("Time %ld, OldDelta %ld\n", time, oldDelta);
		for (i = 0; i < numberOfFlows; i++) {
			scheduleTime = (long) arrayGet(scheduleFlowTime,i) - (long) oldDelta;
			if(scheduleTime <= 0){
				arrayInc(idPacketFlows, i); 
		
				MALLOC(newPacket, sizeof(t_packet));
				newPacket->id = (long) arrayGet(idPacketFlows, i); 
				newPacket->initialTime = time;
				newPacket->currentHop = 0;
				newPacket->flow = i;
#ifdef USE_INTERFERENCE
				newPacket->deliveryProbability = 0.0;
#else
				newPacket->deliveryProbability = 1.0;
#endif
				//newPacket->ETA = graphGetCost(graph, (long) arrayGet(arrayGet(paths, newPacket->flow), 0), (long) arrayGet(arrayGet(paths, newPacket->flow), 1)); //DOES THAT MAKE SENSE?
				//printf("New Packet Created - Time: %lu Flow: %d\n", time, newPacket->flow);
				queuesAddPacket(queues, newPacket, (long) arrayGet(arrayGet(paths, newPacket->flow), 0));
				if (!arrayGet(backoff, (long) arrayGet(arrayGet(paths, newPacket->flow), 0))) {
					otherPacket = queuesFirst(queues, (long) arrayGet(arrayGet(paths, newPacket->flow), 0));
					queuesDelPacket(queues, otherPacket, (long) arrayGet(arrayGet(paths, newPacket->flow), 0));
					arraySet(backoff, (long) arrayGet(arrayGet(paths, newPacket->flow), 0), otherPacket);

					// Fill data regarding backoff. ??
					//otherPacket->ETA = (backoffUnit[simulationConflictNodeIndex(linkIndexBase, newPacket->flow, newPacket->currentHop)] 
					//		* slotTime / ((int) arrayGet(frameTxDurations, newPacket->flow)/1000000.0)) * GRAPH_MULTIPLIER; // First backoff.
					otherPacket->ETA = 0;
					otherPacket->waitingSince = time;
					otherPacket->retries = 0;
					otherPacket->maxRetries = numberOfRetries[simulationConflictNodeIndex(linkIndexBase, otherPacket->flow, otherPacket->currentHop)];

					listAdd(waitingNodes, (void *) (((long) arrayGet(arrayGet(paths, newPacket->flow), newPacket->currentHop)) + 1));
				}
				arraySet(scheduleFlowTime, i, arrayGet(flowTimes, i));	
			} else {
				arraySet(scheduleFlowTime, i, (void *) (long) scheduleTime);
			}

			if(delta > (unsigned long) arrayGet(scheduleFlowTime,i)){
				delta = (unsigned long) arrayGet(scheduleFlowTime,i);
				//printf("2.delta %d\n", delta);
			}	
		}

		/*
		 * Now we loop through the list of the waiting nodes
		 * to see if we can transmit their packets.
		 */
		//printf("New Iteration of Waiting Nodes\n");
		for (node = (long) listBegin(waitingNodes); node; node = (long) listNext(waitingNodes)) {

			/*
			 * Node is stored as node + 1 to avoid NULL values.
			 */
			node--;
//			printf("Node %d\n", node);
			/* 
			 * Always take the packet on the node's backoff buffer.
			 */
			packet = arrayGet(backoff, node);

			/*
			 * Is the packet still in backoff mode or ready to be
			 * transmitted?
			 */
			//printf("Node %d - PACKET ETA: %d\n", node, packet->ETA);
			if (packet->ETA > 0) {

				/*
				 * Backoff is not over yet.
				 * At this point, we just have to 
				 * make sure the packet is not gonna suffer
				 * starvation. To this end, we check if there
				 * are nodes interfering with its backoff right 
				 * now. If there are, we do nothing. But if
				 * there are not, we place a priority block on
				 * every link rooted at neighbors of this node.
				 */
				for (otherPacket = listBegin(onTransmissionPackets); otherPacket; otherPacket = listNext(onTransmissionPackets)) {

					node2 = (long) arrayGet(arrayGet(paths, otherPacket->flow), -otherPacket->currentHop - 1);

					if (graphCheckLinkConflict(graph, node, node2)) break ;
				}

				if((unsigned long) arrayGet(deliveredPacketsFlows, packet->flow) == 0){
					long total_delivered = (long) arrayGet(permanentDeliveredPacketsFlows, packet->flow) / (float) GRAPH_MULTIPLIER;
					if (total_delivered > 0){
						//float interval = packet->waitingSince / total_delivered;
						if(time / total_delivered > packet->waitingSince / total_delivered * 100) {
							//printf("Flow %d starved!\n",packet->flow);
							//printf("Delivered: ");
							//for (i = 0; i < numberOfFlows; i++) {
							//	printf("F%d=%ld|",i, (unsigned long) arrayGet(deliveredPacketsFlows, i));
							//}
							//printf("\n");
							flowStarved = 1;
						}
					}
				}

				if (otherPacket) continue ;

				if (delta > packet->ETA) {

					delta = packet->ETA;
				}

//#ifdef OLD
				neighbors = graphGetNeighbors(graph, node);
				i = 0;
				for (nodep = listBegin(neighbors); nodep; nodep = listNext(neighbors)) {
#ifdef USE_INTERFERENCE
					if(graphCheckLinkConflict(graph, node, * nodep))
#endif
					if (arrayGet(backoff, * nodep)) i++;
				}

				if (time - packet->waitingSince <= i * 2 * GRAPH_MULTIPLIER) continue ;

				/*
				 * Lets priority block all neighbors.
				 */
				for (nodep = listBegin(neighbors); nodep; nodep = listNext(neighbors)) {
#ifdef USE_INTERFERENCE
					if(graphCheckLinkConflict(graph, node, * nodep))
#endif
					arraySet(priorityBlockedNodes, * nodep, (void *) 1);
				}
//#endif				
				continue ;
			}

			/*
			 * Is the necessary link blocked?
			 */
			if (arrayGet(blockedLinks, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop))) {

				/*
				 * Place a block on the priorityBlock.
				 */
				neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
				for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

					arrayInc(priorityBlockedLinks, * link);
				}

				continue ;
			}

			/*
			 * is the link priority blocked?
			 */
			if (arrayGet(priorityBlockedLinks, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop))) {

				/*
				 * Place a block on the priorityBlock.
				 */
				neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
				for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

					arrayInc(priorityBlockedLinks, * link);
				}

				continue ;
			}

			/*
			 * is the source node priority blocked?
			 */
			if (arrayGet(priorityBlockedNodes, (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop))) {

				/*
				 * Place a block on the priorityBlock.
				 */
				neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
				for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

					arrayInc(priorityBlockedLinks, * link);
				}

				continue ;
			}

			/*
			 * If we got here, the link is not blocked in any way. Transmit the packet.
			 */

			path = arrayGet(paths, packet->flow);

			/*
			 * Block links.
			 */

			neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
			for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

				arrayInc(blockedLinks, * link);
			}

#ifdef USE_COLLISION
			//printf("Node %d transmitting blocking nodes: ", node);
			neighbors = graphGetNeighbors(graph, node); //Transmission directly blocked! (Different from conflict graph!)
			for (nodep = listBegin(neighbors); nodep; nodep = listNext(neighbors)) {
				if(graphCheckLinkConflict(graph, node, * nodep)){
					//printf("%d, ", * nodep);
					if((long) arrayGet(nodeIsBusy, * nodep) == 0){ //If the node is the first to block nodep, count the initial blockage time.
						arraySet(nodeBusySince, * nodep, (void *) (long) time); //Set since when the node is blocked due to a busy medium detection.
					}
					arrayInc(nodeIsBusy, * nodep);
				}
			}
			//printf("\n");
#endif

			/*
			 * Packet is going to be transmitted. Check if this is the first link
			 * of the first flow, in which case, we have to save this state.
			 */
			//if (packet->currentHop == 0 && packet->flow == 0 && packet->retries == 0) haveToSaveState = 1;
			//if (packet->currentHop == 0 && packet->retries == 0) haveToSaveState = 1;
			// printf("CURRENT HOP: %d FLOW: %d RETRIES: %d\n",packet->currentHop, packet->flow, packet->retries);

			/*
			 * Update hop and ETA.
			 */
//printf("Acessing pos %d with value %lu\n", simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop), airTime[simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop)]);
			packet->ETA = airTime[simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop)];
			packet->currentHop = -(packet->currentHop + 1);
			// printf("FLOW: %d, NEXT PACKET IN: %d\n", packet->flow, (int) arrayGet(scheduleFlowTime, packet->flow));
			// printf("time %ld: transmiting packet for flow %d\n", time, packet->flow);
			// printf("time %ld: transmiting packet between %d and %d\n", time, (long) arrayGet(path, packet->currentHop), (long) arrayGet(path, packet->currentHop + 1));
			/*
			 * Move the packet to 
			 * the onTransmission list.
			 * Remove the node from the waitingNodes list.
			 */
			listAdd(onTransmissionPackets, packet);
			listDelCurrent(waitingNodes);

#ifdef USE_COLLISION			
			//printf("Node %d transmitting since: %ld\n", node, time);
			arraySet(nodeTransmittingSince, node, (void *) (long) time);
#endif

			int receiver_node = (long) arrayGet(path, -packet->currentHop);
			//printf("Receiver is Node %d\n",receiver_node);

			//setTransmissionStart(graph, node, receiver_node, packet->flow, frameTxDurations, isNodeAReceiver, nodesTransmissions, transmitterNodes, powerRXByNode, time);
			setTransmissionStart(graph, node, receiver_node, packet->flow, packet->ETA, isNodeAReceiver, nodesTransmissions, transmitterNodes, powerRXByNode, time);


			/*
			 * Update delta, if necessary.
			 */
			if (delta > packet->ETA) {

				delta = packet->ETA;
			}

			if (packet->retries == 0) {

				tmp = 1 - sqrt(getLinkSuccessProb(graph, (long) arrayGet(path, -packet->currentHop - 1),
									(long) arrayGet(path, -packet->currentHop)));
				packet->deliveryProbability *= (1 - tmp * tmp * tmp * tmp);

			}
			
		}

		//printf("\n");

		//printf(">>>>> END OF Iteration of Waiting Nodes\n");

		int allStaHaveTransmittedOnce = 1;
		
		for (i = 0; i < numberOfFlows; i++) {
		//	printf(">>>> Flow %d: %d pkts delivered\n",i,(unsigned long) arrayGet(deliveredPacketsFlows, i));
			if ((unsigned long) arrayGet(deliveredPacketsFlows, i) < 1) {
				allStaHaveTransmittedOnce = 0;
				break;
			} 
		}

		if(allStaHaveTransmittedOnce){
			numberOfCycles++;
			for (i = 0; i < numberOfFlows; i++) arraySet(deliveredPacketsFlows, i, 0);
		}

		//if(numberOfCycles >= cyclesLimit) printf("Cycle Limit Achieved!");
		//if(time > timeLimit) printf("Time Limit Reached: %ld", time);
		//if(flowStarved) printf("Flow Starved!");


		if(numberOfCycles >= cyclesLimit || time > timeLimit || flowStarved){
			for (int f = 0; f < numberOfFlows; f++) {

				long total_delivered = (long) arrayGet(permanentDeliveredPacketsFlows, f) / (float) GRAPH_MULTIPLIER;
				long total_sent = (long) arrayGet(permanentSentPacketsFlows, f);
				//printf("Flow %d - Time: %ld Total Sent: %ld Total Delivered: %ld\n",f,time, total_sent, total_delivered);
				if(total_delivered > 0){
					r->meanIntervalPerFlow[f] = time / total_delivered;
					r->packetsLossPerFlow[f] = 100 * (1 - (total_delivered / total_sent));	
				} else {
					// None delivered, All packets lost.
					r->meanIntervalPerFlow[f] = (float) TIME_INFINITY;
					r->packetsLossPerFlow[f] = 100; 
				}
				
				//r->delayFlows[f] = meanDelayFlows[f] / meanDeliveryPerFlow[f];	
			}
			r->isOptimal = 0;

			break;
		}

	}

	for (i = 0; i < graphSize(graph); i++) {

		if ((packet = arrayGet(backoff, i)) == NULL) continue ;

		free(packet);
	}

	free(deliveredPacketsPerFlow);
	//free(oldDeliveredPacketsPerFlow);
	free(meanDeliveryPerFlow);
	//free(oldMeanIntervalPerFlow);
	free(meanSentPerFlow);
	//free(oldSentPacketsPerFlow);
	free(meanDelayFlows);
	//free(oldDelayFlows);
	
#ifdef USE_COLLISION
	arrayFree(permanentNodeAirTime);
	free(permanentNodeAirTime);
	arrayFree(permanentNodeBusyTime);
	free(permanentNodeBusyTime);
	arrayFree(nodeTransmittingSince);
	free(nodeTransmittingSince);
	arrayFree(nodeBusySince);
	free(nodeBusySince);
	arrayFree(nodeIsBusy);
	free(nodeIsBusy);
	free(collisionProbPerFlow);
#endif

	for (i = 0; i < nodeNumber; i++){
		if(arrayGet(isNodeAReceiver,i)){
			listFree(transmitterNodes[i].nodes);
			free(transmitterNodes[i].nodes);
		}
	}

	free(nodesTransmissions);
	free(powerRXByNode);
	free(transmitterNodes);
	arrayFree(isNodeAReceiver);
	free(isNodeAReceiver);

	arrayFree(permanentDeliveredPacketsFlows);
	free(permanentDeliveredPacketsFlows);
	arrayFree(permanentSentPacketsFlows);
	free(permanentSentPacketsFlows);

	arrayFree(delayFlows);
	free(delayFlows);
	arrayFree(idPacketFlows);
	free(idPacketFlows);
	arrayFree(scheduleFlowTime);
	free(scheduleFlowTime);

	free(backoffUnit);
	free(numberOfRetries);
	arrayFree(backoff);
	free(backoff);
	arrayFree(deliveredPacketsFlows);
	free(deliveredPacketsFlows);
	arrayFree(blockedLinks);
	free(blockedLinks);
	arrayFree(priorityBlockedNodes);
	free(priorityBlockedNodes);
	arrayFree(priorityBlockedLinks);
	free(priorityBlockedLinks);
	free(linkIndexBase);
	graphFree(conflict);
	free(conflict);
	queuesFree(queues);
	free(queues);
	listFree(waitingNodes);
	free(waitingNodes);
	listFree(onTransmissionPackets);
	free(onTransmissionPackets);
	free(airTime);
//printf("Leaving at %lu and returning %.2f\n", times(NULL), meanInterval);
//printf("We had %u packets at %llu and %u packets at %llu\n", stateGetDeliveredPackets(oldState), stateGetCurrentTime(oldState), stateGetDeliveredPackets(state), stateGetCurrentTime(state));

	/*
	 * Return the average interval.
	 */
	return(r);
}
		
t_return * simulationSimulateLight(t_graph * graph, t_array * paths, t_array * flowTimes, t_array * frameTxDurations) {

	//clock_t begin = clock();

	int * linkIndexBase;
	t_graph * conflict;
	t_array * path;
	t_array * backoff;
	t_list * neighbors;
	t_list * waitingNodes, * onTransmissionPackets;
	t_array * blockedLinks, * priorityBlockedLinks, * priorityBlockedNodes;
	t_packet * newPacket, * packet, * otherPacket;
	t_array * deliveredPacketsFlows;
	t_weight time, delta, oldDelta;
	int i, j;

	int * link;

	int numberOfFlows;
	long node, node2;

	t_queues * queues;

	int maxFlowsPerNode = 0;
	t_array * flowsPerNode;
	float slotTime = 0.000009; //9us

	//int numberOfLinks = 0;

	t_list * activeNodes;
	t_array * scheduleFlowTime;
	int scheduleTime;
	t_array * idPacketFlows;
	t_array * permanentDeliveredPacketsFlows, * permanentSentPacketsFlows, * transmissionAttemptsPerFlow;

	t_array * totalTransmissionAttemptsPerFlow;

	int flowStarved = 0;
	int starvation_limit = 100;

	int numberOfCycles = 0;
	int cyclesLimit = 5;

	t_weight timeLimit = TIME_INFINITY;
	int limitInSeconds = 10;
	timeLimit = (unsigned long) ((GRAPH_MULTIPLIER * limitInSeconds) / ((long) arrayGet(frameTxDurations,0) / (double) 1000000)); //Divided by 10^6 to convert microseconds to seconds
	
	t_return * r;

	int retry_limit = MAX_RETRIES; 

	numberOfFlows = arrayLength(paths);

	scheduleFlowTime = arrayNew(numberOfFlows);

	deliveredPacketsFlows = arrayNew(numberOfFlows);
	arrayClear(deliveredPacketsFlows);
	

	idPacketFlows = arrayNew(numberOfFlows);
	arrayClear(idPacketFlows);

	permanentDeliveredPacketsFlows = arrayNew(numberOfFlows);
	arrayClear(permanentDeliveredPacketsFlows);
	
	permanentSentPacketsFlows = arrayNew(numberOfFlows);
	arrayClear(permanentSentPacketsFlows);

	transmissionAttemptsPerFlow = arrayNew(numberOfFlows);
	arrayClear(transmissionAttemptsPerFlow);

	totalTransmissionAttemptsPerFlow = arrayNew(numberOfFlows);
	arrayClear(totalTransmissionAttemptsPerFlow);

	int nodeNumber = graphSize(graph);

	double * powerRXByNode;
	MALLOC(powerRXByNode, sizeof(double) * nodeNumber);
	for (i = 0; i < nodeNumber; i++) powerRXByNode[i] = dbmToW(NOISE); //Power received by each node (receiver), initialized with Noise

	t_array * isNodeAReceiver;
	isNodeAReceiver = arrayNew(nodeNumber);
	arrayClear(isNodeAReceiver);

	
	t_array * zeroFlow;
	zeroFlow = arrayNew(numberOfFlows);
	arrayClear(zeroFlow);
	

	t_transmission * nodesTransmissions;
	MALLOC(nodesTransmissions, sizeof(t_transmission) * nodeNumber);
	memset(nodesTransmissions, 0, nodeNumber * sizeof(t_transmission));

	flowsPerNode = arrayNew(graphSize(graph));
	arrayClear(flowsPerNode);
	for (i = 0; i < numberOfFlows; i++) {
		//printf("Flow %d - FlowTime=%d FrameTxDuration=%d us\n" , i, (int) arrayGet(flowTimes, i), (int) arrayGet(frameTxDurations, i));
		arraySet(scheduleFlowTime,i,arrayGet(flowTimes, i));

		node = (long) arrayGet(arrayGet(paths, i), 0);
		arrayInc(flowsPerNode, node);
		if ((long) arrayGet(flowsPerNode, node) > maxFlowsPerNode) maxFlowsPerNode = (long) arrayGet(flowsPerNode, node);

		//numberOfLinks += (arrayLength(arrayGet(paths, i)) - 1);
	}

	arrayFree(flowsPerNode);
	free(flowsPerNode);

	backoff = arrayNew(graphSize(graph));
	arrayClear(backoff);

	for (i = 0; i < numberOfFlows; i++) {
		for (j = 1; j < arrayLength(arrayGet(paths, i)); j++) {
			int nodeId = (long) arrayGet(arrayGet(paths, i), j);
			arraySet(isNodeAReceiver, nodeId, (void *) (long) 1);
		}
	}

	t_transmitters * transmitterNodes;
	
	MALLOC(transmitterNodes, sizeof(t_transmitters) * nodeNumber);
	memset(transmitterNodes, 0, nodeNumber * sizeof(t_transmitters));
	for (i = 0; i < nodeNumber; i++){
		nodesTransmissions[i].ongoing = 0;
		if(arrayGet(isNodeAReceiver,i)){
			transmitterNodes[i].nodes = listNew();
		}
	}

	/*
	 * Compute conflict graph for the input paths.
	 */
	MALLOC(linkIndexBase, sizeof(int) * numberOfFlows);
	conflict = simulationConflictGraph(graph, paths, linkIndexBase);
//graphPrint(conflict);
	/*
	 * Allocate queueing information.
	 */
	queues = queuesNew(graphSize(graph), 2 * maxFlowsPerNode);
	queuesAddPaths(queues, paths);
	activeNodes = queuesActiveNodes(queues);

	/*
	 * We'll keep an updated state of the links which 
	 * are currently blocked.
	 */
	blockedLinks = arrayNew(graphSize(conflict));
	priorityBlockedLinks = arrayNew(graphSize(conflict));
	priorityBlockedNodes = arrayNew(graphSize(graph));
	arrayClear(blockedLinks);

	/*
	 * We'll keep track of the time here.
	 */
	time = 0.0;

	/*
	 * We also keep track of 'delta', the interval
	 * until the next event. Since we don't know
	 * the value beforehand, we must computed.
	 */
	delta = TIME_INFINITY;

	/*
	 * We'll have a list for nodes waiting to 
	 * transmit and a list for packets on transmission.
	 */
	waitingNodes = listNew();
	onTransmissionPackets = listNew();

	/* Return */
	MALLOC(r, sizeof(t_return));
	MALLOC(r->meanIntervalPerFlow, sizeof(float) * numberOfFlows);
	MALLOC(r->packetsLossPerFlow, sizeof(float) * numberOfFlows);
	MALLOC(r->delayFlows, sizeof(float) * numberOfFlows);

	MALLOC(r->optimal, sizeof(t_optimal_cycle));
	MALLOC(r->optimal->packetDeliveredBetweenStates, sizeof(float) * numberOfFlows);
	MALLOC(r->optimal->packetSentBetweenStates, sizeof(float) * numberOfFlows);
	MALLOC(r->optimal->timeBetweenStates, sizeof(float) * numberOfFlows);

	float * rssiTransmitterReceiver;
	int * flowIdPriority;
	MALLOC(rssiTransmitterReceiver, numberOfFlows * sizeof(float));
	MALLOC(flowIdPriority, numberOfFlows * sizeof(int));

	//printf("[");
	for (i = 0; i < numberOfFlows; i++) {
		rssiTransmitterReceiver[i] = (float) getLinkSignal(graph, (long) arrayGet(arrayGet(paths, i), 0), (long) arrayGet(arrayGet(paths, i), 1));
		//printf("%.2f, ", rssiStaAp[i]);
		//flowIdPriority[i] = (long) arrayGet(arrayGet(paths, i), 0);
		flowIdPriority[i] = i;
	}
	//printf("]\n");

	quickSort(rssiTransmitterReceiver, flowIdPriority, 0, numberOfFlows - 1, 1);

/*
	printf("[");
	for (i = 0; i < numberOfFlows; i++) {
		printf("%.2f, ", rssiStaAp[i]);
	}
	printf("]\n");

	printf("[");
	for (i = 0; i < numberOfFlows; i++) {
		printf("%ld, ", (long) arrayGet(arrayGet(paths, flowIdPriority[i]), 0));
	}
	printf("]\n");

	printf("[");
	for (i = 0; i < numberOfFlows; i++) {
		printf("%d, ", flowIdPriority[i]);
	}
	printf("]\n");
*/

	
	/*
	 * Initialization: iterate through all flows and put
	 * their first packets either on transmission, on backoff
	 * or on buffer.
	 */
	//for (i = 0; i < numberOfFlows; i++) {
	//for (i = numberOfFlows - 1; i >= 0; i--) {

	for (int idx = 0; idx < numberOfFlows; idx++) {
		i = flowIdPriority[idx];
		
		path = arrayGet(paths, i);

		/*
		double link_success_prob = getLinkSuccessProb(graph, (long) arrayGet(path, 0), (long) arrayGet(path, 1));
		if(link_success_prob < 0.01){
			int nid = (long) arrayGet(arrayGet(paths, i), 0);
			//printf("Node %d success probability is very low: %f\n",nid, link_success_prob);
			arraySet(zeroFlow, i, (void *) (long) 1);
		}
		

		if((unsigned long) arrayGet(zeroFlow, i) == 1){
			//printf("Flow %d disabled -  %f\n",i, link_success_prob);
			//continue;
		}
		*/
		

		MALLOC(newPacket, sizeof(t_packet));
		arrayInc(idPacketFlows, i);
		newPacket->id = (long) arrayGet(idPacketFlows, i);
		newPacket->initialTime = time;
		newPacket->flow = i;
#ifdef USE_INTERFERENCE
				newPacket->deliveryProbability = 0.0;
#else
				newPacket->deliveryProbability = 1.0;
#endif


		/*
		 * Is the necessary link blocked?
		 */
		if (arrayGet(blockedLinks, simulationConflictNodeIndex(linkIndexBase, i, 0))) {

			/*
			 * Yes, packet stays in hop 0.
			 */
			newPacket->currentHop = 0;

			/*
			 * In this first set of transmissions, we do not simulate
			 * the backoff because all nodes would have their backoff
			 * couters at the same time. Hence, we skip this useless
			 * step and go ahead transmitting packets. Nevertheless,
			 * a node may not be able to transmit a packet right away
			 * because of another previously scheduled conflicting packet.
			 * In this case, the packet to be transmitted must be kept 
			 * on the transmitters buffer for another opportunity. There
			 * are two distinct scenarios that can lead to this situation:
			 * In the most probable scenario, we'll keep this blocked packet 
			 * in the backoff buffer of the node (i.e., we assume it was in the
			 * backoff buffer, the backoff counter has reached zero and now 
			 * the node must wait for an opportunity to transmit). However, 
			 * in case of multiple flows rooted at the same node, this spot (the 
			 * backoff buffer) might already be occupied. In this case, 
			 * we leave the packet at the node's regular buffer.
			 */
			if (arrayGet(backoff, (long) arrayGet(path, 0))) {

				/*
				 * Case 1: backoff buffer is already taken.
				 * Add the packet to the node's queue.
				 */
				queuesAddPacket(queues, newPacket, (long) arrayGet(path, 0));
			}
			else {

				newPacket->retries = 0;
				//newPacket->maxRetries = numberOfRetries[simulationConflictNodeIndex(linkIndexBase, newPacket->flow, newPacket->currentHop)];
				newPacket->maxRetries = retry_limit;
				newPacket->ETA = 0; // First backoff is already done.
				newPacket->waitingSince = 0;
				arraySet(backoff, (long) arrayGet(path, 0), newPacket);
				listAdd(waitingNodes, (void *) (((long) arrayGet(path, 0)) + 1));
			}
		}
		else {

			/*
			 * No, it is transmitted. We code that
			 * by saying the packet is in the -1 hop.
			 */
			newPacket->currentHop = -1;
//printf("Acessing pos %d with value %lu\n", simulationConflictNodeIndex(linkIndexBase, i, 0), airTime[simulationConflictNodeIndex(linkIndexBase, i, 0)]);
			//newPacket->ETA = airTime[simulationConflictNodeIndex(linkIndexBase, i, 0)];
			newPacket->ETA = microsecondsToSimTime(frameTxDurations, newPacket->flow, (long) arrayGet(frameTxDurations, newPacket->flow));
//#ifndef USE_INTERFERENCE
//			tmp = 1 - sqrt(getLinkSuccessProb(graph, (long) arrayGet(path, 0), (long) arrayGet(path, 1)));
//			newPacket->deliveryProbability *= (1 - tmp * tmp * tmp * tmp);
//#endif
			/*
			 * Fill also information regarding the backoff.
			 */
			newPacket->retries = 0;
			//newPacket->maxRetries = numberOfRetries[simulationConflictNodeIndex(linkIndexBase, i, 0)];
			newPacket->maxRetries = retry_limit;
			arraySet(backoff, (long) arrayGet(path, 0), newPacket);

			/*
			 * Update delta, if necessary.
			 */

			if (delta > newPacket->ETA) {
				delta = newPacket->ETA;
			}

			/*
			 * Block links.
			 */
			neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, i, 0));
			for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

				arrayInc(blockedLinks, * link);
			}

			int nodeId = (long) arrayGet(arrayGet(paths, i), 0);

			/*
			 * Also add it to the onTransmissionPackets list,
			 * so that we know this packet is disputing
			 * the wireless medium.
			 */
			listAdd(onTransmissionPackets, newPacket);

			int receiver_node = (long) arrayGet(arrayGet(paths, i), 1);
			//printf("Receiver is Node %d\n",receiver_node);

			//printf("Time: %ld - Node %d WILL TRANSMIT!\n", time, nodeId);

			setTransmissionStart(graph, nodeId, receiver_node, newPacket->flow, newPacket->ETA, isNodeAReceiver, nodesTransmissions, transmitterNodes, powerRXByNode, time);

			//queuesAddPacket(queues, newPacket, (long) arrayGet(arrayGet(paths, newPacket->flow), 0));
			//stateAddBuffer(state, simulationConflictNodeIndex(linkIndexBase, newPacket->flow, newPacket->currentHop));
			
		}
	}

	/*
	 * Main loop:
	 * 0) Update backoff counters.
	 * 1) Loop through the packets of the onTransmissionPackets,
	 * updating the remaining transmission time and updating delta.
	 * If the new ETA is 0, handle the packet arrival.
	 * 2) Loop through the waitingNodes list trying to 
	 * transmit each packet and (possibly) updating delta.
	 */
	while(1) {

		arrayClear(priorityBlockedLinks);
		arrayClear(priorityBlockedNodes);

		/*
		 * Update time variables.
		 */
		time += delta;
		oldDelta = delta;
		delta = TIME_INFINITY;
		//printf("Simulation time: %ld | Limit is:%ld\n",time, timeLimit);
		/*
		 * Update backoffs.
		 */
		for (node = (long) listBegin(activeNodes); node; node = (long) listNext(activeNodes)) {

			node--;

			if ((packet = arrayGet(backoff, node)) == NULL) continue ;

			/*
			 * The packet in the backoff buffer can be under transmission.
			 * We ignore those.
			 */
			if (packet->currentHop < 0) continue ;

			if (packet->ETA <= 0) continue ;

			/*
			 * See if any of the ongoing transmissions affects 
			 * the backoff counter (prevents it from decreasing).
			 */

			for (otherPacket = listBegin(onTransmissionPackets); otherPacket; otherPacket = listNext(onTransmissionPackets)) {

				node2 = (long) arrayGet(arrayGet(paths, otherPacket->flow), -otherPacket->currentHop - 1);

				//printf(">>>> N1: %d, N2: %d, GRAPH COST: %d, CONFLICT LIMIAR: %f\n", node, node2, graphGetCost(graph, node, node2), CONFLICT_LIMIAR);
				
				if (graphCheckLinkConflict(graph, node, node2)) {
					//printf("%d <-> %d CONFLICTS!\n", node, node2);
					break;
				} 
			}

			if (!otherPacket) {

				/*
				 * No neighbor was transmitting.
				 * Backoff counter is decreased.
				 */

				//printf("Decreasing backoff of node %d\n", node);

				packet->ETA -= oldDelta;

			}
			/*
			t_weight backoffTotal = getAverageBackoffBasedOnRetries(frameTxDurations, packet->flow, packet->retries, slotTime);
			if((backoffTotal - packet->ETA) > 0){
				if((backoffTotal * (time - packet->waitingSince)) / (backoffTotal - packet->ETA) > timeLimit - time){
					//printf("Node %ld will probably not transmit until the end of simulation\n", node);
				}
			}
			if(packet->ETA > timeLimit - time){
				//printf("Node %ld will DEFINETELY not transmit until the end of simulation. Backoff:%ld, SimRemainingTime: %ld\n", node, packet->ETA, timeLimit - time);
			}
			*/
		}

		/*
		 * Update status of the packets being transmitted.
		 */

		for (packet = listBegin(onTransmissionPackets); packet; packet = listNext(onTransmissionPackets)) {

			packet->ETA -= oldDelta;

			if (packet->ETA <= 0) {

				if (packet->ETA < 0){
					printf("Error: Packet transmission ended, but ETA is negative! %ld\n", packet->ETA);
					exit(1);
				}

				/*
				 * This packet has just arrived at its
				 * next hop. Fix the fields.
				 */
				packet->currentHop *= -1;

//printf("At time %ld, Packet just arrived at hop %d for flow %d with probability %f\n", time, packet->currentHop, packet->flow, packet->deliveryProbability);
				/*
				 * Unblock (or at least decrease its
				 * contribution) the links previous
				 * blocked.
				 */
				neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop - 1));
				for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

					arrayDec(blockedLinks, * link);
				}

				/*
				 * Remove the packet from the onTransmissionPackets list.
				 */
				listDelCurrent(onTransmissionPackets);

				int nodeId = (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop - 1);

				//printf("Node %d finished transmission at: %ld\n", nodeId, time);

				int receiver_node = (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop);
				//printf("Receiver is Node %d\n",receiver_node);
				setTransmissionEnd(graph, nodeId, receiver_node, packet->flow, flowTimes, isNodeAReceiver, nodesTransmissions, transmitterNodes, powerRXByNode, time);
				packet->deliveryProbability = packet->deliveryProbability + (1 - packet->deliveryProbability) * nodesTransmissions[nodeId].successRate;
				//printf("Packet Delivery probability:%lf\n", packet->deliveryProbability);
				if(packet->deliveryProbability > 1 || packet->deliveryProbability < 0){
					printf("Error! Packet delivery probability is below 0 or above 1!");
					exit(1);
				}

				arrayInc(transmissionAttemptsPerFlow, packet->flow);
				arrayInc(totalTransmissionAttemptsPerFlow, packet->flow);
				

				/*
				 * But did the packet really arrive, or do we need more
				 * retransmissions?
				 */
				//printf("Flow %d Packet MAX Retries: %d\n",packet->flow, packet->maxRetries);
				//printf("Packet probability: %lf\n", packet->deliveryProbability);
				if (packet->deliveryProbability < 0.5 && packet->retries < packet->maxRetries) {

					/*
					 * We need more retries. Put the packet 
					 * back on the source node's backoff buffer.
					 * We do this by decreasing currentHop and
					 * reseting the backoff counter.
					 */

					packet->retries++;

					packet->currentHop--;
					packet->ETA = getAverageBackoffBasedOnRetries(frameTxDurations, packet->flow, packet->retries, slotTime);
					packet->waitingSince = time;

					listAdd(waitingNodes, (void *) (((long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop)) + 1));

				}
				else {

					/*
					 * We have
					 * to place the next packet on the backoff buffer 
					 * of the source node (if one exists).
					 */

					node = (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop - 1);
					if (queuesSize(queues, node) > 0) {

						otherPacket = queuesFirst(queues, node);
						queuesDelPacket(queues, otherPacket, node);
						arraySet(backoff, node, otherPacket);

						otherPacket->waitingSince = time;
						otherPacket->retries = 0;
						otherPacket->maxRetries = retry_limit;
						otherPacket->ETA = getAverageBackoffBasedOnRetries(frameTxDurations, otherPacket->flow, otherPacket->retries, slotTime);
						//printf("Packet ETA (dynamic): %ld\n", otherPacket->ETA);

						listAdd(waitingNodes, (void *) (((long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop - 1)) + 1));

					}
					else {

						arraySet(backoff, node, NULL);
					}

					if(packet->deliveryProbability >= 0.5){

						/*
						* Has the packet arrived in its final
						* destination?
						*/
						if (packet->currentHop == arrayLength(arrayGet(paths, packet->flow)) - 1) {

							/*
							* Yes. Update the number of delivered packets and
							* free the packet.
							*/

							arraySet(permanentDeliveredPacketsFlows, packet->flow, (void *) ((long) (packet->deliveryProbability * GRAPH_MULTIPLIER) + (long) arrayGet(permanentDeliveredPacketsFlows, packet->flow)));
							
							//printf("Packet of Flow %d delivered with probability %f. (Total Delivered:%f)\n", packet->flow, packet->deliveryProbability, ((long) arrayGet(permanentDeliveredPacketsFlows, packet->flow)) / (float) GRAPH_MULTIPLIER);

							//printf("Packet Flow %d ID=%d", packet->flow, packet->id);
							arrayInc(permanentSentPacketsFlows, packet->flow);
							//printf("Packet of Flow %d sent. (Total Sent:%ld)\n",packet->flow, arrayGet(permanentSentPacketsFlows, packet->flow));

							arrayInc(deliveredPacketsFlows, packet->flow);

							free(packet);
						}
						else {

							/*
							* Add the packet to the node's queue. Then, if the node
							* is not currently performing a backoff, take the
							* first packet on the queue and start the backoff procedure. 
							*/
							queuesAddPacket(queues, packet, (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop));
							if (!arrayGet(backoff, (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop))) {

								otherPacket = queuesFirst(queues, (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop));
								queuesDelPacket(queues, otherPacket, (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop));
								arraySet(backoff, (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop), otherPacket);

								/* 
								* Fill data regarding backoff.
								*/
	//							otherPacket->ETA = 0.025833333 * GRAPH_MULTIPLIER; // First backoff: 15.5 slots.

								//otherPacket->ETA = (backoffUnit[simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop)] 
								//		* slotTime / ((long) arrayGet(frameTxDurations,otherPacket->flow)/1000000.0)) * GRAPH_MULTIPLIER; // First backoff.
								otherPacket->waitingSince = time;
								otherPacket->retries = 0;
								//otherPacket->maxRetries = numberOfRetries[simulationConflictNodeIndex(linkIndexBase, otherPacket->flow, otherPacket->currentHop)];
								otherPacket->maxRetries = retry_limit;

								otherPacket->ETA = getAverageBackoffBasedOnRetries(frameTxDurations, otherPacket->flow, otherPacket->retries, slotTime);

								listAdd(waitingNodes, (void *) (((long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop)) + 1));
							}
						}
					}
				}
			}
			else {

				/*
				 * This packet continues to be transmited.
				 * Update delta, if necessary.
				 */
				if (delta > packet->ETA) {

					delta = packet->ETA;
				}

			}
		}


		/* Schedule */	
		// printf("Time %ld, OldDelta %ld\n", time, oldDelta);
		//for (i = 0; i < numberOfFlows; i++) {
		for (int idx = 0; idx < numberOfFlows; idx++) {
			i = flowIdPriority[idx];

			//if((unsigned long) arrayGet(zeroFlow, i) == 1){
				//continue;
			//}
			
			scheduleTime = (long) arrayGet(scheduleFlowTime,i) - (long) oldDelta;
			if(scheduleTime <= 0){
				arrayInc(idPacketFlows, i); 
		
				MALLOC(newPacket, sizeof(t_packet));
				newPacket->id = (long) arrayGet(idPacketFlows, i); 
				newPacket->initialTime = time;
				newPacket->currentHop = 0;
				newPacket->flow = i;
#ifdef USE_INTERFERENCE
				newPacket->deliveryProbability = 0.0;
#else
				newPacket->deliveryProbability = 1.0;
#endif
				//newPacket->ETA = graphGetCost(graph, (long) arrayGet(arrayGet(paths, newPacket->flow), 0), (long) arrayGet(arrayGet(paths, newPacket->flow), 1)); //DOES THAT MAKE SENSE?
				//printf("New Packet Created - Time: %lu Flow: %d\n", time, newPacket->flow);
				queuesAddPacket(queues, newPacket, (long) arrayGet(arrayGet(paths, newPacket->flow), 0));
				if (!arrayGet(backoff, (long) arrayGet(arrayGet(paths, newPacket->flow), 0))) {
					otherPacket = queuesFirst(queues, (long) arrayGet(arrayGet(paths, newPacket->flow), 0));
					queuesDelPacket(queues, otherPacket, (long) arrayGet(arrayGet(paths, newPacket->flow), 0));
					arraySet(backoff, (long) arrayGet(arrayGet(paths, newPacket->flow), 0), otherPacket);

					// Fill data regarding backoff. ??
					//otherPacket->ETA = (backoffUnit[simulationConflictNodeIndex(linkIndexBase, newPacket->flow, newPacket->currentHop)] 
					//		* slotTime / ((int) arrayGet(frameTxDurations, newPacket->flow)/1000000.0)) * GRAPH_MULTIPLIER; // First backoff.
					otherPacket->ETA = 0;
					otherPacket->waitingSince = time;
					otherPacket->retries = 0;
					//otherPacket->maxRetries = numberOfRetries[simulationConflictNodeIndex(linkIndexBase, otherPacket->flow, otherPacket->currentHop)];
					otherPacket->maxRetries = retry_limit;
					listAdd(waitingNodes, (void *) (((long) arrayGet(arrayGet(paths, newPacket->flow), newPacket->currentHop)) + 1));
				}
				arraySet(scheduleFlowTime, i, arrayGet(flowTimes, i));	
			} else {
				arraySet(scheduleFlowTime, i, (void *) (long) scheduleTime);
			}

			if(delta > (unsigned long) arrayGet(scheduleFlowTime,i)){
				delta = (unsigned long) arrayGet(scheduleFlowTime,i);
				//printf("2.delta %d\n", delta);
			}	
		}

		/*
		 * Now we loop through the list of the waiting nodes
		 * to see if we can transmit their packets.
		 */
		//printf("New Iteration of Waiting Nodes\n");
		for (node = (long) listBegin(waitingNodes); node; node = (long) listNext(waitingNodes)) {

			/*
			 * Node is stored as node + 1 to avoid NULL values.
			 */
			node--;
//			printf("Node %d\n", node);
			/* 
			 * Always take the packet on the node's backoff buffer.
			 */
			packet = arrayGet(backoff, node);

			/*
			 * Is the packet still in backoff mode or ready to be
			 * transmitted?
			 */
			//printf("Node %d - PACKET ETA: %d\n", node, packet->ETA);
			if (packet->ETA > 0) {

				/*
				 * Backoff is not over yet.
				 * At this point, we just have to 
				 * make sure the packet is not gonna suffer
				 * starvation. To this end, we check if there
				 * are nodes interfering with its backoff right 
				 * now. If there are, we do nothing. But if
				 * there are not, we place a priority block on
				 * every link rooted at neighbors of this node.
				 */
				for (otherPacket = listBegin(onTransmissionPackets); otherPacket; otherPacket = listNext(onTransmissionPackets)) {

					node2 = (long) arrayGet(arrayGet(paths, otherPacket->flow), -otherPacket->currentHop - 1);

					if (graphCheckLinkConflict(graph, node, node2)) break ;
				}

				

				/*
				 * Starvation detection
				 *
				 * Checks if the current packet wait time (time - packet->waitingSince) is greater than starvation_limit * the average time spent for one attempt
				 * In other words, if the current wait time would be enough to have N <starvation_limit> attempts, the flow is considered as starved.
				 * 
				 */
				
				long total_attempts = (long) arrayGet(totalTransmissionAttemptsPerFlow, packet->flow);
				if (total_attempts > 0){
					//printf("%ld > %ld\n", time - packet->waitingSince, 100 * (packet->waitingSince / total_attempts));
					if(time - packet->waitingSince > starvation_limit * (packet->waitingSince / total_attempts)) {
						arraySet(zeroFlow, packet->flow, (void *) (long) 1);
						//flowStarved = 1;
					}
				}
				
				

				if (otherPacket) continue ;

				if (delta > packet->ETA) {

					delta = packet->ETA;
				}

#ifdef OLD
				neighbors = graphGetNeighbors(graph, node);
				i = 0;
				for (nodep = listBegin(neighbors); nodep; nodep = listNext(neighbors)) {
#ifdef USE_INTERFERENCE
					if(graphCheckLinkConflict(graph, node, * nodep))
#endif
					if (arrayGet(backoff, * nodep)) i++;
				}

				if (time - packet->waitingSince <= i * 2 * GRAPH_MULTIPLIER) continue ;

				/*
				 * Lets priority block all neighbors.
				 */
				for (nodep = listBegin(neighbors); nodep; nodep = listNext(neighbors)) {
#ifdef USE_INTERFERENCE
					if(graphCheckLinkConflict(graph, node, * nodep))
#endif
					arraySet(priorityBlockedNodes, * nodep, (void *) 1);
				}
#endif				
				continue ;
			}

			// printf("Simulation time: %ld\n",time);
			//printf("Time: %ld - Node %ld backoff has ended and is ready to transmit if possible\n", time, node);

			/*
			 * Is the necessary link blocked?
			 */
			if (arrayGet(blockedLinks, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop))) {

				/*
				 * Place a block on the priorityBlock.
				 */
				neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
				for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

					arrayInc(priorityBlockedLinks, * link);
				}

				continue ;
			}

			/*
			 * is the link priority blocked?
			 */
			if (arrayGet(priorityBlockedLinks, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop))) {

				/*
				 * Place a block on the priorityBlock.
				 */
				neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
				for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

					arrayInc(priorityBlockedLinks, * link);
				}

				continue ;
			}

			/*
			 * is the source node priority blocked?
			 */
			if (arrayGet(priorityBlockedNodes, (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop))) {

				/*
				 * Place a block on the priorityBlock.
				 */
				neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
				for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

					arrayInc(priorityBlockedLinks, * link);
				}

				continue ;
			}

			/*
			 * If we got here, the link is not blocked in any way. Transmit the packet.
			 */

			path = arrayGet(paths, packet->flow);

			/*
			 * Block links.
			 */

			neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
			for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

				arrayInc(blockedLinks, * link);
			}

			/*
			 * Packet is going to be transmitted. Check if this is the first link
			 * of the first flow, in which case, we have to save this state.
			 */
			//if (packet->currentHop == 0 && packet->flow == 0 && packet->retries == 0) haveToSaveState = 1;
			//if (packet->currentHop == 0 && packet->retries == 0) haveToSaveState = 1;
			// printf("CURRENT HOP: %d FLOW: %d RETRIES: %d\n",packet->currentHop, packet->flow, packet->retries);

			/*
			 * Update hop and ETA.
			 */
//printf("Acessing pos %d with value %lu\n", simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop), airTime[simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop)]);
			packet->ETA = microsecondsToSimTime(frameTxDurations, packet->flow, (long) arrayGet(frameTxDurations, packet->flow));
			packet->currentHop = -(packet->currentHop + 1);
			// printf("FLOW: %d, NEXT PACKET IN: %d\n", packet->flow, (int) arrayGet(scheduleFlowTime, packet->flow));
			// printf("time %ld: transmiting packet for flow %d\n", time, packet->flow);
			// printf("time %ld: transmiting packet between %d and %d\n", time, (long) arrayGet(path, packet->currentHop), (long) arrayGet(path, packet->currentHop + 1));
			/*
			 * Move the packet to 
			 * the onTransmission list.
			 * Remove the node from the waitingNodes list.
			 */
			listAdd(onTransmissionPackets, packet);
			listDelCurrent(waitingNodes);

			int receiver_node = (long) arrayGet(path, -packet->currentHop);
			//printf("Receiver is Node %d\n",receiver_node);

			//printf("Time: %ld - Node %ld WILL TRANSMIT!\n", time, node);

			//setTransmissionStart(graph, node, receiver_node, packet->flow, frameTxDurations, isNodeAReceiver, nodesTransmissions, transmitterNodes, powerRXByNode, time);
			setTransmissionStart(graph, node, receiver_node, packet->flow, packet->ETA, isNodeAReceiver, nodesTransmissions, transmitterNodes, powerRXByNode, time);


			/*
			 * Update delta, if necessary.
			 */
			if (delta > packet->ETA) {

				delta = packet->ETA;
			}
			
		}

		//printf("\n");

		//printf(">>>>> END OF Iteration of Waiting Nodes\n");

		int allStaHaveTransmittedOnce = 1;
		
		for (i = 0; i < numberOfFlows; i++) {
			if ((unsigned long) arrayGet(zeroFlow, i) == 0 && (unsigned long) arrayGet(transmissionAttemptsPerFlow, i) == 0) {
			//if ((unsigned long) arrayGet(transmissionAttemptsPerFlow, i) < 1) {
				//printf("Flow %d has not transmitted once.\n",i);
				allStaHaveTransmittedOnce = 0;
				break;
			}
		}

		if(allStaHaveTransmittedOnce){
			numberOfCycles++;
			arrayClear(transmissionAttemptsPerFlow);
		}

		if(numberOfCycles >= cyclesLimit || time > timeLimit || flowStarved){

			for (int f = 0; f < numberOfFlows; f++) {

				long total_delivered = (long) arrayGet(permanentDeliveredPacketsFlows, f) / (float) GRAPH_MULTIPLIER;
				long total_sent = (long) arrayGet(permanentSentPacketsFlows, f);
				//printf("Flow %d - Time: %ld Total Sent: %ld Total Delivered: %ld\n",f,time, total_sent, total_delivered);
				if(total_delivered > 0){
					r->meanIntervalPerFlow[f] = time / total_delivered;
					r->packetsLossPerFlow[f] = 100 * (1 - (total_delivered / total_sent));
					r->isOptimal = 0;
				} else {
					// None delivered, All packets lost.
					r->meanIntervalPerFlow[f] = (float) TIME_INFINITY;
					r->packetsLossPerFlow[f] = 100;
					r->isOptimal = 0;
				}
				
				//r->delayFlows[f] = meanDelayFlows[f] / meanDeliveryPerFlow[f];	
			}

			

			/*
			 * Flows statistics (For debug purposes):
			 */ 

			//clock_t end = clock();
			//printf("Execution Time: %lf\n",((double)(end - begin) / CLOCKS_PER_SEC));
			
			/*
			printf("Flow Link Quality (No Interference): ");
			for (i = 0; i < numberOfFlows; i++) {
				path = arrayGet(paths, i);
				printf("F%d=%f|",i, (double) getLinkSuccessProb(graph, (long) arrayGet(path, 0), (long) arrayGet(path, 1)));
			}
			printf("\n");

			printf("Total Attempts: ");
			for (i = 0; i < numberOfFlows; i++) {
				printf("F%d=%ld|",i, (long) arrayGet(totalTransmissionAttemptsPerFlow, i));
			}
			printf("\n");

			//printf("Zero Flow: ");
			//for (i = 0; i < numberOfFlows; i++) {
			//	printf("F%d=%ld|",i, (long) arrayGet(zeroFlow, i));
			//}
			//printf("\n");


			printf("Delivered: ");
			for (i = 0; i < numberOfFlows; i++) {
				printf("F%d=%f|",i, (long) arrayGet(permanentDeliveredPacketsFlows, i) / (float) GRAPH_MULTIPLIER);
			}
			printf("\n");

			printf("Throuputs (if packet size is 8000 for all flows): ");
			for (i = 0; i < numberOfFlows; i++) {
				printf("F%d=%f|",i, CHUNKSIZE / (r->meanIntervalPerFlow[i] * ((long) arrayGet(frameTxDurations, i))) * GRAPH_MULTIPLIER);
			}
			printf("\n");

			r->isOptimal = 0;

			if(numberOfCycles >= cyclesLimit) {
				printf("Reason: Max cycles reached!\n");
			}

			if(flowStarved == 1){
				printf("Reason: Flow starved!\n");
				getchar();
				//exit(1);
			}
			
			if(time > timeLimit){
				printf("Reason: Time limit!\n");
				getchar();
				//exit(1);
			}
			*/

			break;
		}

	}

	for (i = 0; i < graphSize(graph); i++) {

		if ((packet = arrayGet(backoff, i)) == NULL) continue ;

		free(packet);
	}

	for (i = 0; i < nodeNumber; i++){
		if(arrayGet(isNodeAReceiver,i)){
			listFree(transmitterNodes[i].nodes);
			free(transmitterNodes[i].nodes);
		}
	}

	free(nodesTransmissions);
	free(powerRXByNode);
	free(transmitterNodes);
	free(flowIdPriority);
	free(rssiTransmitterReceiver);
	arrayFree(zeroFlow);
	free(zeroFlow);
	arrayFree(isNodeAReceiver);
	free(isNodeAReceiver);
	
	arrayFree(permanentDeliveredPacketsFlows);
	free(permanentDeliveredPacketsFlows);
	arrayFree(permanentSentPacketsFlows);
	free(permanentSentPacketsFlows);
	arrayFree(transmissionAttemptsPerFlow);
	free(transmissionAttemptsPerFlow);
	arrayFree(totalTransmissionAttemptsPerFlow);
	free(totalTransmissionAttemptsPerFlow);

	arrayFree(idPacketFlows);
	free(idPacketFlows);
	arrayFree(scheduleFlowTime);
	free(scheduleFlowTime);

	arrayFree(backoff);
	free(backoff);
	arrayFree(deliveredPacketsFlows);
	free(deliveredPacketsFlows);
	arrayFree(blockedLinks);
	free(blockedLinks);
	arrayFree(priorityBlockedNodes);
	free(priorityBlockedNodes);
	arrayFree(priorityBlockedLinks);
	free(priorityBlockedLinks);
	free(linkIndexBase);
	graphFree(conflict);
	free(conflict);
	queuesFree(queues);
	free(queues);
	listFree(waitingNodes);
	free(waitingNodes);
	listFree(onTransmissionPackets);
	free(onTransmissionPackets);
	//free(airTime);
//printf("Leaving at %lu and returning %.2f\n", times(NULL), meanInterval);
//printf("We had %u packets at %llu and %u packets at %llu\n", stateGetDeliveredPackets(oldState), stateGetCurrentTime(oldState), stateGetDeliveredPackets(state), stateGetCurrentTime(state));

	/*
	 * Return the average interval.
	 */
	return(r);
}


