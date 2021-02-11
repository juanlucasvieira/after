#define _ISOC99_SOURCE
#include <math.h>
#include <string.h>

//#include <sys/times.h>

#include "simulation.h"
#include "memory.h"
#include "list.h"
#include "graph.h"
#include "array.h"
#include "stack.h"
#include "state.h"

typedef struct {

	t_list ** packets;
	t_list * activeNodes;
	int numberOfNodes;
} t_queues;

typedef struct {

	int flow;
	t_weight initialTime;
	int currentHop;
	t_weight ETA;
	int lastIteration;
	int schedule;
} t_packet;


int simulationConflictNodeIndex(int * linkIndexBase, int pathIndex, int linkIndex) {

	return(linkIndexBase[pathIndex] + linkIndex);
}

t_queues * queuesNew(int numberOfNodes) {

	t_queues * queues;

	MALLOC(queues, sizeof(t_queues));
	MALLOC(queues->packets, numberOfNodes * sizeof(t_list *));
	memset(queues->packets, 0, numberOfNodes * sizeof(t_list *));

	queues->activeNodes = listNew();

	queues->numberOfNodes = numberOfNodes;

	return(queues);
}

void queuesAddNode(t_queues * queues, unsigned long node) {

	if (queues->packets[node]) return;

	queues->packets[node] = listNew();
	/*
	 * Avoid 0, as it would be confusing with NULL (end of list).
	 */
	listAdd(queues->activeNodes, (void *) (node + 1));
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

			queuesAddNode(queues, (unsigned long) arrayGet(path, j));
		}
	}
}

void queuesFree(t_queues * queues) {

	unsigned long i;

	for (i = (unsigned long) listBegin(queues->activeNodes);
		i; i = (unsigned long) listNext(queues->activeNodes)) {

		listFree(queues->packets[i-1]);
		free(queues->packets[i-1]);
	}
	free(queues->packets);
	listFree(queues->activeNodes);
	free(queues->activeNodes);
}

void queuesAddPacket(t_queues * queues, t_packet * packet, int node) {

	listAdd(queues->packets[node], packet);
}

void queuesDelPacket(t_queues * queues, t_packet * packet, int node) {

	listDel(queues->packets[node], packet);
}

/*
 * TODO: this function assumes two things:
 * 1) Only deterministic coding is possible, meaning only two packets can 
 * be coded together.
 * 2) Coding is only possible if the next hop of P1 is the previous hop for
 * P2 and vice-versa.
 * This two conditions can be overcome, by inserting a heavier processinng.
 */
t_packet * queuesFindCodingPartner(t_queues * queues, t_packet * packet, t_array * paths, int node,
									t_array * blockedLinks, t_array * priorityBlockedLinks, 
									int * linkIndexBase) {
//return(NULL);
	t_packet * p;
	t_list * nodeQueue;
	unsigned long prevHopP1, prevHopP2, nextHopP1, nextHopP2;
//printf("Trying to find coding partner at node %d\n", node);
	if (packet->currentHop == 0) return(NULL);
//printf("Current hop is not 0. Continuing...\n");
	prevHopP1 = (unsigned long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop - 1);
	nextHopP1 = (unsigned long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop + 1);

	nodeQueue = queues->packets[node];
	for (p = listBegin(nodeQueue); p; p = listNext(nodeQueue)) {
//printf("Evaluating packet %p\n", p);
		if (p == packet) continue ;

//printf("Not equal to current packet\n");
		if (p->currentHop == 0) continue ;
//printf("Not in its first hop\n");

		prevHopP2 = (unsigned long) arrayGet(arrayGet(paths, p->flow), p->currentHop - 1);
		if (prevHopP2 != nextHopP1) continue ;
//printf("Previous hop match 1\n");

		nextHopP2 = (unsigned long) arrayGet(arrayGet(paths, p->flow), p->currentHop + 1);
		if (prevHopP1 != nextHopP2) continue ;
//printf("Previous hop match 2\n");

		if (arrayGet(blockedLinks, simulationConflictNodeIndex(linkIndexBase, p->flow, p->currentHop))) continue ;
//printf("Packet is not blocked\n");

		if (arrayGet(priorityBlockedLinks, simulationConflictNodeIndex(linkIndexBase, p->flow, p->currentHop))) continue ;
//printf("Packet is not priority blocked\n");

		return(p);
	}

	return(NULL);
}

t_graph * simulationConflictGraph(t_graph * graph, t_array * paths, int * linkIndexBase) {

	t_graph * conflict;
	t_array * path1, * path2;
	int numberOfLinks;
	int i, j, k, l;
	long head1, head2, tail1, tail2;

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
			tail1 = (long) arrayGet(path1, j+1);
			for (k = 0; k < arrayLength(paths); k++) {

				path2 = arrayGet(paths, k);
				for (l = 0; l < arrayLength(path2) - 1; l++) {

					head2 = (long) arrayGet(path2, l);
					tail2 = (long) arrayGet(path2, l+1);

					if (graphGetCost(graph, head1, head2) < GRAPH_INFINITY) {

						graphAddLink(conflict, 
							simulationConflictNodeIndex(linkIndexBase, i, j),
							simulationConflictNodeIndex(linkIndexBase, k, l),
							1);
					}
					else if (graphGetCost(graph, tail1, head2) < GRAPH_INFINITY) {

						graphAddLink(conflict, 
							simulationConflictNodeIndex(linkIndexBase, i, j),
							simulationConflictNodeIndex(linkIndexBase, k, l),
							1);
					}
					else if (graphGetCost(graph, head1, tail2) < GRAPH_INFINITY) {

						graphAddLink(conflict, 
							simulationConflictNodeIndex(linkIndexBase, i, j),
							simulationConflictNodeIndex(linkIndexBase, k, l),
							1);
					}
				}
			}
		}
	}

//printf("Conflict graph:\n\n");
//graphPrint(conflict);
	return(conflict);
}

#define STATE_HASH_SIZE		1024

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

/*
 * The following constant represents the maximum number of 
 * delivered packets we'll generate trying to find stead-state during 
 * the simulation. 
 */
#define MAX_SIM_DELIVERED_PACKETS 5000

t_return * simulationSimulate(t_graph * graph, t_array * paths, t_array * flowTimes) {

	int * linkIndexBase;
	t_graph * conflict;
	t_array * path;
	t_list * neighbors;
	t_list * onBufferPackets, * onTransmissionPackets;
	t_array * blockedLinks, * priorityBlockedLinks;
	t_packet * newPacket, * packet, * codedPacket;
	t_state * oldState, * state;
	t_stateStorage * stateStorage;
	t_weight time, delta, oldDelta;
	int i;
	int countTime = 1000;
	int * link;
	int deliveredPackets;
	int slots;
	int numberOfFlows;
	float meanInterval;
	t_queues * queues;
	t_return * r;
	t_array * countFlowTimes;
	
	
	
    printf("Entering simulation at %lu\n", times(NULL));
	numberOfFlows = arrayLength(paths);

	/*
	 * Compute conflict graph for the input paths.
	 */
	MALLOC(linkIndexBase, sizeof(int) * numberOfFlows);
	conflict = simulationConflictGraph(graph, paths, linkIndexBase);
	//graphPrint(conflict);
	/*
	 * Allocate queueing information.
	 */
	queues = queuesNew(graphSize(graph));
	queuesAddPaths(queues, paths);

	/*
	 * We'll keep an updated state of the links which 
	 * are currently blocked.
	 */
	blockedLinks = arrayNew(graphSize(conflict));
	priorityBlockedLinks = arrayNew(graphSize(conflict));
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
	delta = GRAPH_INFINITY;

	/*
	 * Finally, we keep track of the number of
	 * delivered packets.
	 */
	deliveredPackets = 0;

	/*
	 * We'll have a list for packets on 
	 * buffer and a list for packets on transmission.
	 */
	onBufferPackets = listNew();
	onTransmissionPackets = listNew();

	/*
	 * Build an initial state.
	 */
	state = stateNew(slots);

	
	
	countFlowTimes = arrayNew(numberOfFlows);
	
	/*
	 * Initialization: iterate through all flows and put
	 * their first packets either on flow or on buffer.
	 */
	 
	
	 
	for (i = 0; i < numberOfFlows; i++) {

		
		path = arrayGet(paths, i);
		
		arraySet(countFlowTimes, i, 0);
		
		MALLOC(newPacket, sizeof(t_packet));
		newPacket->initialTime = time;
		newPacket->flow = i;
		newPacket->schedule = 1;

		/*
		 * Is the necessary link blocked?
		 */
		if (arrayGet(blockedLinks, simulationConflictNodeIndex(linkIndexBase, i, 0))) {

			/*
			 * Yes, packet stays in hop 0.
			 */
			newPacket->currentHop = 0;

			/*
			 * Add the information about this packet staying on the
			 * buffer to the current state.
			 */
			stateAddBuffer(state, simulationConflictNodeIndex(linkIndexBase, i, newPacket->currentHop));

			/*
			 * Add the packet to the node's queue.
			 */
			queuesAddPacket(queues, newPacket, (long) arrayGet(path, 0));
			
			/*
			 * Also add it to the onBufferPackets list,
			 * so that we know this packet is disputing
			 * the wireless medium.
			 */
			listAdd(onBufferPackets, newPacket);
		}
		else {

			/*
			 * No, it is transmitted. We coded that
			 * by saying the packet is in the -1 hop.
			 */
			newPacket->currentHop = -1;
			newPacket->ETA = graphGetCost(graph, (long) arrayGet(path, 0), (long) arrayGet(path, 1));

			/*
			 * Update delta, if necessary.
			 */
			if (delta > newPacket->ETA) {

				delta = newPacket->ETA;
			}

			//printf("flow %d, delta %d, linkBase %d\n", i, delta, * linkIndexBase);
			/*
			 * Block links.
			 */
			neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, i, 0));
			for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

				arrayInc(blockedLinks, * link);
				//printf("block %d\n", * link);
				
			}

			/*
			 * Add the transmission information to the current state.
			 */
			stateAddTransmission(state, simulationConflictNodeIndex(linkIndexBase, i, 0), newPacket->ETA);

			/*
			 * Also add it to the onTransmissionPackets list,
			 * so that we know this packet is disputing
			 * the wireless medium.
			 */
			 
			
			
			listAdd(onTransmissionPackets, newPacket);
		}
	}

	stateSetCurrentTime(state, 0.0);
	stateSetDeliveredPackets(state, 0);
	stateLookupAndStore(state, stateStorage);

	/*
	 * Main loop:
	 * 1) Loop through the packets of the onTransmissionPackets,
	 * updating the remaining transmission time and updating delta.
	 * If the new ETA is 0, handle the packet arrival.
	 * 2) Loop through the onBufferPackets list trying to 
	 * transmit each packet and (possibly) updating delta.
	 */
	 
	MALLOC(r, sizeof(t_return));
	r->flow = arrayNew(numberOfFlows); 
	r->time = arrayNew(numberOfFlows); 
	r->delivery = arrayNew(numberOfFlows); 
	for(i = 0; i<numberOfFlows; i++){
		arraySet(r->flow, i, 0);
		arraySet(r->time, i, 0);
		arraySet(r->delivery, i, 0);
		
	}	
	 
	while(1) {

		/*
		 * Clear some variables.
		 */
		state = stateNew(slots);
		arrayClear(priorityBlockedLinks);

		/*
		 * Update time variables.
		 */
		time += delta;
		oldDelta = delta;
		delta = GRAPH_INFINITY;
		
		
		
		for (packet = listBegin(onTransmissionPackets); packet; packet = listNext(onTransmissionPackets)) {

			packet->ETA -= oldDelta;

			if (packet->ETA <= 0) {

				/*
				 * This packet has just arrived at its
				 * next hop. Fix the fields.
				 */
				packet->currentHop *= -1;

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

				/*
				 * Did the packet just used the first hop?
				 */
				
				
				
				if (packet->currentHop == 1 && packet->schedule == 1){
						
						
						
						
						printf("flow %d, initialTime %d, time = %d, Interval %d, delta %d, ETA %d\n", packet->flow, packet->initialTime, time, (int) time-packet->initialTime, delta, packet->ETA);
						
						/*
						 * Yes, it means we have to place a new 
						 * packet competing for the first link.
						 */
						
						MALLOC(newPacket, sizeof(t_packet));
						newPacket->initialTime = time;
						newPacket->currentHop = 0;
						newPacket->flow = packet->flow;
						listAdd(onBufferPackets, newPacket);
						queuesAddPacket(queues, newPacket, (long) arrayGet(arrayGet(paths, newPacket->flow), 0));
					
					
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
					//printf("final:flow %d, hop %d\n",packet->flow, packet->currentHop);
					
					free(packet);
					deliveredPackets++;
				}
				else {

					/*
					 * Add the packet to the node's queue and to
					 * the onBufferPackets list.
					 */
					//printf("buffer: flow %d, hop %d\n",packet->flow, packet->currentHop);
					
					queuesAddPacket(queues, packet, (long) arrayGet(arrayGet(paths, packet->flow), packet->currentHop));
					listAdd(onBufferPackets, packet);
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
				
				//printf("listTransmission flow %d, delta %d\n", packet->flow, delta);
				stateAddTransmission(state, simulationConflictNodeIndex(linkIndexBase, packet->flow, -packet->currentHop - 1), packet->ETA);
			}
		}
		
		
		
		

		/*
		 * Schedule   
		 */
		
		
		
		
		/////

		/*
		 * Now we loop through the list of the packets on buffer 
		 * to see if we can transmit them.
		 */
		for (packet = listBegin(onBufferPackets); packet; packet = listNext(onBufferPackets)) {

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

				stateAddBuffer(state, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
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

				stateAddBuffer(state, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
				continue ;
			}

			/*
			 * If we got here, the link is not blocked in any way. Transmit the packet.
			 * See if there is a coding partner.
			 */
			path = arrayGet(paths, packet->flow);
			codedPacket = queuesFindCodingPartner(queues, packet, paths,
					(unsigned long) arrayGet(path, packet->currentHop),
					blockedLinks, priorityBlockedLinks, linkIndexBase);

			/*
			 * Take packet out of the node's buffer.
			 */
			queuesDelPacket(queues, packet, (unsigned long) arrayGet(path, packet->currentHop));

			/*
			 * Block links.
			 */

			neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
			for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

				arrayInc(blockedLinks, * link);
			}

			/*
			 * Update hop and ETA.
			 */
			 
			 

			packet->ETA = graphGetCost(graph,
					(long) arrayGet(path, packet->currentHop),
					(long) arrayGet(path, packet->currentHop + 1));
			packet->currentHop = -(packet->currentHop + 1);
			
			
			
			/*for (j = 0; j < arrayLength(path) - 1; j++) {
	
					//printf("%ld -> ", (long) arrayGet(path, j));
			}

			//printf("hop %d fluxo %d \n",packet->currentHop, packet->flow);
			*/
			stateAddTransmission(state, simulationConflictNodeIndex(linkIndexBase, packet->flow, -packet->currentHop - 1), packet->ETA);
			//printf("time %.2f: transmiting packet between %d and %d\n", time, (long) arrayGet(path, packet->currentHop), (long) arrayGet(path, packet->currentHop + 1));
			//printf("time %.2f: transmiting packet between %d and %d\n", time, (long) arrayGet(path, packet->currentHop), (long) arrayGet(path, packet->currentHop + 1));

			/*
			 * Move the packet from the onBuffer list to 
			 * the onTransmission list.
			 */
			 
			 
			 
			 
			if (packet->currentHop == -1){
				//if (arrayGet(countFlowTimes, packet->flow) == 0)	
				//{
					printf("packet %d %d\n", packet->flow, arrayGet(countFlowTimes, packet->flow));
					packet->schedule = 1; 
					arraySet(countFlowTimes, packet->flow, arrayGet(flowTimes, packet->flow));
				
					
				//}
				arraySet(countFlowTimes, packet->flow, arrayGet(countFlowTimes, packet->flow)-1);
			}
			
			
			listAdd(onTransmissionPackets, packet);
			listDelCurrent(onBufferPackets);

			/*
			 * Update delta, if necessary.
			 */
			if (delta > packet->ETA) {

				delta = packet->ETA;
			}

			/*
			 * If there is a coding partner, do the same with it.
			 */
			if (codedPacket) {

				packet = codedPacket;
				path = arrayGet(paths, packet->flow);
				queuesDelPacket(queues, packet, (unsigned long) arrayGet(path, packet->currentHop));

				/*
				 * Block links.
				 */

				neighbors = graphGetNeighbors(conflict, simulationConflictNodeIndex(linkIndexBase, packet->flow, packet->currentHop));
				for (link = listBegin(neighbors); link; link = listNext(neighbors)) {

					arrayInc(blockedLinks, * link);
				}

				/*
				 * Update hop and ETA.
				 */

				packet->ETA = graphGetCost(graph,
						(long) arrayGet(path, packet->currentHop),
						(long) arrayGet(path, packet->currentHop + 1));
				packet->currentHop = -(packet->currentHop + 1);

				stateAddTransmission(state, simulationConflictNodeIndex(linkIndexBase, packet->flow, -packet->currentHop - 1), packet->ETA);
				
				/*
				 * Move the packet from the onBuffer list to 
				 * the onTransmission list.
				 */
				listAdd(onTransmissionPackets, packet);
				listDel(onBufferPackets, packet);

				/*
				 * Update delta, if necessary.
				 */
				if (delta > packet->ETA) {

					delta = packet->ETA;
				}
			}
			
			
		
			
			//******* Fazer a media com os valores antigos -> definir na estrutura return o Time e o Delivery de cada fluxo para encontrar a média
            if(deliveredPackets>0){
                if((int) arrayGet(r->delivery,packet->flow)>0 && (int) arrayGet(r->time,packet->flow)>0){
                        if((deliveredPackets - (int) arrayGet(r->delivery,packet->flow))>0){
                        arraySet(r->time, packet->flow, (int) time - (int) arrayGet(r->time,packet->flow));
                        arraySet(r->delivery, packet->flow, deliveredPackets - (int) arrayGet(r->delivery,packet->flow));
                    
                        
                       
                            arraySet(r->flow, packet->flow, (int) arrayGet(r->time,packet->flow) / (deliveredPackets - (int) arrayGet(r->delivery,packet->flow)));
                        
                       // if(packet->flow==0) printf("1flow  %d  time    %d  delivey %d\n", packet->flow,(int) arrayGet(r->time,packet->flow),(int) arrayGet(r->delivery,packet->flow));
                    }
                }else{
                    //arraySet(r->flow, packet->flow, ((int) time) / ((int) deliveredPackets));
                    
                    arraySet(r->time, packet->flow, (int) time);
                    arraySet(r->delivery, packet->flow, deliveredPackets);
                   // if(packet->flow==0) printf("2flow  %d  time    %d  delivey %d\n", packet->flow,(int) arrayGet(r->time,packet->flow),(int) arrayGet(r->delivery,packet->flow));
                }
            }
			
            
            
           
			
			
		}
        
        

		stateSetCurrentTime(state, time);
		
		stateSetDeliveredPackets(state, deliveredPackets);
		oldState = stateLookupAndStore(state, stateStorage);
		
		
		
		if (oldState != NULL) {
		
			meanInterval = ((float) (stateGetCurrentTime(state) - stateGetCurrentTime(oldState))) /
			                ((float) (stateGetDeliveredPackets(state) - stateGetDeliveredPackets(oldState)));
			//printf("Cost %.2f - %llu/%u  %.2f\n", meanInterval,stateGetCurrentTime(state)-stateGetCurrentTime(oldState), stateGetDeliveredPackets(state)-stateGetDeliveredPackets(oldState),stateGetDeliveredPackets(state)-stateGetDeliveredPackets(oldState)/(stateGetDeliveredPackets(state)-stateGetDeliveredPackets(oldState)/1000));
			
			
			stateFree(state);
			free(state);

			//break ;
		}

		if (deliveredPackets > MAX_SIM_DELIVERED_PACKETS) {
			//printf("Cost %.2f - %llu/%u  %.2f\n", meanInterval,((float) time), ((float) deliveredPackets), ((float) deliveredPackets)/(((float) time)/1000));

			meanInterval = ((float) time) / ((float) deliveredPackets);
			//printf("*************Failed to find stead-state. Using %.2f as estimate (%llu/%d)\n", meanInterval, time, deliveredPackets);
			
			break ;
		}
	}

	/*
	 * TODO: free a bunch of memory.
	 */

   
    arrayFree(blockedLinks);
	free(blockedLinks);
	arrayFree(priorityBlockedLinks);
	free(priorityBlockedLinks);
	free(linkIndexBase);
	stateStorageFreeWithData(stateStorage);
	free(stateStorage);
	graphFree(conflict);
	free(conflict);
	queuesFree(queues);
	free(queues);
	listFreeWithData(onBufferPackets);
	free(onBufferPackets);
	listFreeWithData(onTransmissionPackets);
	free(onTransmissionPackets);


//printf("Leaving and returning %.2f\n", meanInterval);
//printf("Cost %.2f - We had %u packets at(Delivery) %llu and (CurrentTime)  %u packets at (currentTime) %llu\n", meanInterval, stateGetDeliveredPackets(oldState), stateGetCurrentTime(oldState), stateGetDeliveredPackets(state), stateGetCurrentTime(state));
//printf(" delivery: %u	 meanIterval: %.2f\n",stateGetDeliveredPackets(state),meanInterval);

	/*
	 * Return the average interval.
	 */
	 		
	 r->meanInterval=meanInterval;
	 
	return(r);
}
		


