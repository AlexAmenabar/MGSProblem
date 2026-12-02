#include "libMGSP.hpp"
#include "queue.hpp"
#include "eventQueue.hpp"
#include "jobQueue.hpp"
#include <cmath>

// Tcomp = C * S / P + (1-S) * C
unsigned int computeComputationTime(unsigned int C, unsigned int N, float S, unsigned int SYNC, float *E, unsigned int minN, unsigned int K){

    unsigned int div = ceil((float)E[N-minN] * (float)N * (float)K);
    unsigned int t = ceil((C + div - 1) / (div));
    return t;

    /*unsigned int Cp = ceil((float)C * S);
    unsigned int Cs = ceil((float)C * (1.0 - S));


    unsigned int TcompPar = ceil((Cp + N - 1)  / N);
    unsigned int Tsync = (N-1) * SYNC;
    return (TcompPar + Cs + Tsync);*/
}

// Tcomm = 
unsigned int computeCommunicationTime(unsigned int M, allocation_t *alloc, cluster_t *cluster, unsigned int CPT){

    // compute time required for communication (worst pair of GPUs)
    unsigned int commTime = 0, tmpCommTime = 0;
    unsigned int latency = 0;
    unsigned int BW = 0;

    // find the worst GPU pair (in terms of communication time)
    for(unsigned int gpu1 = 0; gpu1 < alloc->nGPUs - 1; gpu1++){

        for(unsigned int gpu2 = gpu1+1; gpu2 < alloc->nGPUs; gpu2++){

            // reinitialize latency
            latency = 0;

            // get global GPU identifiers (cluster index)
            unsigned int g1 = alloc->gpus[gpu1];
            unsigned int g2 = alloc->gpus[gpu2];

            // get the nodes of the GPUs
            unsigned int n1 = cluster->nodeOfGPU[g1];
            unsigned int n2 = cluster->nodeOfGPU[g2];

            // local indices
            unsigned int l1 = g1 - cluster->firstGPUPerNode[n1];
            unsigned int l2 = g2 - cluster->firstGPUPerNode[n2];            
            unsigned int index;

            // if both GPUs are in the same node, compute using intra-node latency and BW
            if(n1 == n2){

                //printf(" l1 = %u, l2 = %u, g1 = %u, g2 = %u, n = %u,\n", l1,l2,g1,g2,cluster->nGPUsPerNode[n1]);
                //fflush(stdout);
                
                index = l1 * cluster->nGPUsPerNode[n1] + l2;
                BW = cluster->nodeBW[n1][index];
                latency = cluster->nodeLatencies[n1][index];
            }
            // else, BW is the lower between nodes and inter-nodes, and latency the sum
            else{

                // get interconnect BW: lower in the [node - interconnect - node] path
                BW = cluster->interBW[n1 * cluster->N + n2];  // we can consider that the inter node BW is the bottleneck 
                latency = cluster->interLatencies[n1 * cluster->N + n2];
                

                //printf("Node[%zu, %zu] = %zu %zu", n1, n2, BW, latency);
                //fflush(stdout);
            }

            // compute communication time

            //printf(" gpu1 = %u | gpu2 = %u | latency = %u | M = %u | BW = %u | nGPUS = %u | index = %u\n", gpu1, gpu2, latency, M, BW, alloc->nGPUs, index);
            //fflush(stdout);


            // call the corresponding function for the job communication pattern
            switch(CPT){

                // allgather
                case 0: { 
                    unsigned int PxBW = alloc->nGPUs * BW;
                    tmpCommTime = ceil((M + PxBW - 1) / PxBW) + latency;
                    break;
                }
                // allreduce
                case 1: {
                    unsigned int PxBW = alloc->nGPUs * BW;
                    tmpCommTime = ceil((M + PxBW - 1) / PxBW) + latency;
                    tmpCommTime *= 2;
                    break;
                }
                // centralized barrier
                case 2: {
                    tmpCommTime = latency;
                    break;
                }
                // flat-tree broadcast
                case 3: {
                    tmpCommTime = ceil((M + BW - 1) / BW) + latency;
                    break;
                }
                // chain broadcast
                case 4: {
                    tmpCommTime = (ceil((M + BW - 1) / BW) + latency) * (alloc->nGPUs - 1);
                    break;
                }
            }


            // find the maximum
            if(tmpCommTime > commTime)
                commTime = tmpCommTime;
        }
    }

    return commTime;
}

// compute time required to execute an iteration where:
// T = Tcomp + Tcomm

unsigned int computeTotalTime(job_t *job, cluster_t *cluster){

    // get job information
    allocation_t *alloc = &(job->allocation[0]); // only the first allocation is enough

    // compute C and M
    unsigned int C = 0;
    unsigned int M = 0;
    unsigned int compTime = 0;
    unsigned int commTime = 0;
    for(unsigned int it = 0; it < job->nIterations; it++){

        unsigned int tmpcompTime = computeComputationTime(job->C[it], alloc->nGPUs, job->S[it], job->SYNC[it], job->E[it], job->minR[it], 1000);
        //unsigned int tmpcommTime = computeCommunicationTime(job->M[it], alloc, cluster);

        unsigned int tmpcommTime = computeCommunicationTime(job->M[it], alloc, cluster, job->CPT[it]);
        
        compTime += tmpcompTime;
        commTime += tmpcommTime;
        //commTime += tmpcommTime;

        //printf("%u + %u = %u\n", tmpcompTime, tmpcommTime, tmpcompTime + tmpcommTime);
        //fflush(stdout);
    }

    //unsigned int C = job->totalC;
    //unsigned int M = job->totalM;
    //unsigned int S = job->S;

    // initialize computation and communication times
    //unsigned int compTime = computeComputationTime(C, alloc->nGPUs, S);


    // return execution time
    return compTime + commTime;
}

unsigned int computeIterationTime(job_t *job, cluster_t *cluster){

    // get job information
    unsigned int cIt = job->currentIteration;
    unsigned int C = job->C[cIt];
    unsigned int M = job->M[cIt];
    float S = job->S[cIt];
    allocation_t *alloc = &(job->allocation[cIt]);

    // initialize computation and communication times
    unsigned int compTime = computeComputationTime(C, alloc->nGPUs, S, job->SYNC[cIt], job->E[cIt], job->minR[cIt], 1000);
    unsigned int commTime = computeCommunicationTime(M, alloc, cluster, job->CPT[cIt]);

    printf("%u + %u = %u\n", compTime, commTime, compTime + commTime);

    // return execution time
    return compTime + commTime;
}

unsigned int computeIterationComputationTime(job_t *job, cluster_t *cluster){

    // get job information
    unsigned int cIt = job->currentIteration;
    unsigned int C = job->C[cIt];
    unsigned int M = job->M[cIt];
    float S = job->S[cIt];
    allocation_t *alloc = &(job->allocation[cIt]);

    // initialize computation and communication times
    unsigned int compTime = computeComputationTime(C, alloc->nGPUs, S, job->SYNC[cIt], job->E[cIt], job->minR[cIt], 1000);

    // return execution time
    return compTime;
}

unsigned int computeIterationCommunicationTime(job_t *job, cluster_t *cluster){

    // get job information
    unsigned int cIt = job->currentIteration;
    unsigned int C = job->C[cIt];
    unsigned int M = job->M[cIt];
    float S = job->S[cIt];
    allocation_t *alloc = &(job->allocation[cIt]);

    // initialize computation and communication times
    unsigned int commTime = computeCommunicationTime(M, alloc, cluster, job->CPT[cIt]);

    // return execution time
    return commTime;
}


void manageMonitorization(EventQueue *evQueue, unsigned int t, job_t *job, cluster_t *cluster, unsigned int computationTime, unsigned int communicationTime){

    // if its the first job iteraion, indicate that no monitorization data is available
    if(job->currentIteration == 0)
        job->monitored = false;
    
    // initialize jobMonitor structure
    jobMonitor_t *jobMonitor = (jobMonitor_t*)calloc(1,sizeof(jobMonitor_t));
    jobMonitor->u = (float)getUtilization(job, computationTime, communicationTime) / 100.0;
    jobMonitor->c = (float)getNetworkThroughput(job, communicationTime);;
    jobMonitor->l = job->allocation[job->currentIteration].topoScore;

    // create end event at [t + delay]
    event_t *monitorEvent = createMonitorEvent(job, JOB_INFO, t + cluster->delay, jobMonitor);

    // initialize monitor node
    Node<event_t*> *eventMonitorNode = (Node<event_t*>*)calloc(1, sizeof(Node<event_t*>));
    eventMonitorNode->data = monitorEvent;

    printf(" >>>> Utilization of job %zu at iteration %zu: %f %f\n", 
        job->jobId, job->currentIteration, jobMonitor->u * 100, jobMonitor->c);
    fflush(stdout);

    // add event to the event queue
    evQueue->addElementByTimeStep(eventMonitorNode);
}


void launchJob(EventQueue *evQueue, unsigned int t, job_t *job, cluster_t *cluster, simulationConf_t *simConf){

    // initialize end event node and event structures
    Node<event_t*> *eventNode = (Node<event_t*>*)calloc(1, sizeof(Node<event_t*>));
    event_t *endEvent;

    // calculate the time required to execute the iteration / job
    unsigned int computeTime, computationTime, communicationTime;

    // get the number of iterations
    unsigned int nIterations = job->nIterations;

    // register iteration start time step
    job->allocation[job->currentIteration].sIt = t;

    // compute execution times
    computationTime = computeIterationComputationTime(job,cluster); // computation time
    communicationTime = computeIterationCommunicationTime(job,cluster); // communication time
    computeTime = computationTime + communicationTime; // total iteration time

    // manage job monitorization
    manageMonitorization(evQueue, t, job, cluster, computationTime, communicationTime);

    // create [END_IT] or END event when iteration finishes
    if(job->currentIteration + 1 == nIterations)
        endEvent = createEvent(job, END, t + computeTime);
    else
        endEvent = createEvent(job, END_IT, t + computeTime);

    // link event to event node
    eventNode->data = endEvent;

    printf(" >>> Job %zu (iteration %zu) launched with %zu GPUs at %zu (finish at %zu)\n", job->jobId, job->currentIteration, job->allocation[job->currentIteration].nGPUs, t, eventNode->data->t);
    fflush(stdout);

    // ad event to the event queue
    evQueue->addElementByTimeStep(eventNode);
}

void reconfigureJob(EventQueue *evQueue, unsigned int t, job_t *job, cluster_t *cluster, simulationConf_t *simConf){

    // get reconfiugration related job information
    unsigned int cIt = job->currentIteration;
    unsigned int O = job->O; // reconfiguration time

    // associate job to allocation
    job->reconfAllocation[cIt].job = job;

    // reconfiguration started
    job->reconfAllocation[cIt].sIt = t;

    // get GPUs involved
    allocation_t *cAllocation = &job->allocation[cIt]; 
    allocation_t *nAllocation = &job->allocation[cIt + 1];

    // allocate current and next resources during 
    job->reconfAllocation[cIt].nGPUs = cAllocation->nGPUs + nAllocation->nGPUs;
    job->reconfAllocation[cIt].gpus = (unsigned int*)calloc(job->reconfAllocation[cIt].nGPUs, sizeof(unsigned int));
    
    for(unsigned int g = 0; g < cAllocation->nGPUs; g++)
        job->reconfAllocation[cIt].gpus[g] = cAllocation->gpus[g];

    for(unsigned int g = 0; g < nAllocation->nGPUs; g++)
        job->reconfAllocation[cIt].gpus[g+cAllocation->nGPUs] = nAllocation->gpus[g];
    
    // create end reconfiguration event
    Node<event_t*> *eventNode = (Node<event_t*>*)calloc(1, sizeof(Node<event_t*>));
    event_t *endEvent = createEvent(job, END_RECONF, t + O + cluster->delay); // add delay too

    // add event to the event queue
    eventNode->data = endEvent;

    evQueue->addElementByTimeStep(eventNode);

    return;
}


// monitorization
unsigned int getUtilization(job_t* job, unsigned int computationTime, unsigned int communicationTime){

    // get current job allocation
    unsigned int cIt = job->currentIteration;
    allocation_t *alloc = &(job->allocation[cIt]);

    float futil = ((float)job->C[cIt] / ((float)alloc->nGPUs * 1000.0 * (float)(communicationTime + computationTime)));
    //job->allocation[job->currentIteration].util = (unsigned int)(futil * 100);

    return (unsigned int)(futil * 100); //job->allocation[job->currentIteration].util;
}

unsigned int getNetworkThroughput(job_t* job, unsigned int communicationTime){

    //job->allocation[job->currentIteration].throughput = job->M[job->currentIteration];

    return job->M[job->currentIteration]; //job->M[job->currentIteration];
}