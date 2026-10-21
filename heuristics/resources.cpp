#include "libMGSP.hpp"
#include "jobQueue.hpp"


/* Initialize cluster topology score */

topoInfo_t findOptInNode(cluster_t *cluster, unsigned int node, unsigned int req){

    unsigned int gpusInNode = cluster->nGPUsPerNode[node];

    topoInfo_t optTopo;
    optTopo.BW = 0;
    optTopo.latency = 999999999;

    // if req does not fit in a group size, update req
    while(gpusInNode % req != 0 && req < gpusInNode){
        req ++;
    }

    if(req > gpusInNode)
        return optTopo;

    // Given the previous assumption, if groups fit with the number of GPUs, we know that the optimal BW will be in one of the groups
    // find the link with worst bandwidth and latency (min, max)
    for(unsigned int group = 0; group < gpusInNode / req; group ++){

        unsigned int groupBW = 999999999, groupLat = 0;

        // loop over the GPUs in the group and find the bottleneck links
        for(unsigned int gpu1 = 0; gpu1<req-1; gpu1++){
            
            for (unsigned int gpu2 = gpu1+1; gpu2 < req; gpu2 ++){

                unsigned int pairBW = cluster->nodeBW[node][(gpu1 + group * req) * gpusInNode + (gpu2 + group * req)];
                unsigned int pairLat = cluster->nodeLatencies[node][(gpu1 + group * req) * gpusInNode + (gpu2 + group * req)];

                if(pairBW <= groupBW && pairLat >= groupLat){

                    groupBW = pairBW;
                    groupLat = pairLat;
                }
            }
        }

        // a allocation will be better if (i) BW is higher; (ii) latency is lower; (iii) both
        if(groupBW >= optTopo.BW && groupLat <= optTopo.latency){

            optTopo.BW = groupBW;
            optTopo.latency = groupLat;
        }
    }

    return optTopo;
}

// req is the numnber of nodes
topoInfo_t findOptInterNode(cluster_t *cluster, unsigned int req){

    topoInfo_t optTopo;
    optTopo.BW = 0;
    optTopo.latency = 999999999;


    // Given the previous assumption, if groups fit with the number of GPUs, we know that the optimal BW will be in one of the groups
    // find the link with worst bandwidth and latency (min, max)
    for(unsigned int group = 0; group < gpusInNode / req; group ++){

        unsigned int groupBW = 999999999, groupLat = 0;

        // loop over the GPUs in the group and find the bottleneck links
        for(unsigned int gpu1 = 0; gpu1<req-1; gpu1++){
            
            for (unsigned int gpu2 = gpu1+1; gpu2 < req; gpu2 ++){

                unsigned int pairBW = cluster->nodeBW[node][(gpu1 + group * req) * gpusInNode + (gpu2 + group * req)];
                unsigned int pairLat = cluster->nodeLatencies[node][(gpu1 + group * req) * gpusInNode + (gpu2 + group * req)];

                if(pairBW <= groupBW && pairLat >= groupLat){

                    groupBW = pairBW;
                    groupLat = pairLat;
                }
            }
        }

        // a allocation will be better if (i) BW is higher; (ii) latency is lower; (iii) both
        if(groupBW >= optTopo.BW && groupLat <= optTopo.latency){

            optTopo.BW = groupBW;
            optTopo.latency = groupLat;
        }
    }

    return optTopo;
}

topoInfo_t findOptTopoFatTree(cluster_t *cluster, unsigned int req){

    topoInfo_t optTopo;
    optTopo.BW = 0;
    optTopo.BW = cluster->interBW[1];
    optTopo.latency = 999999999;

    
}

//TODO
void initializeTopologyRank(cluster_t *cluster){

    // get cluster information
    unsigned int nNodes = cluster->N;
    unsigned int nGPUs = cluster->nGPUs;
    unsigned int maxGPUsNode = 0;

    // find the node with most GPUs
    for(unsigned int node = 0; node<nNodes; node++){

        if(cluster->nGPUsPerNode[node] > maxGPUsNode){

            maxGPUsNode = cluster->nGPUsPerNode[node]; 
        }
    }

    // allocate memory for storing the optimal topology score for each GPU request
    topoInfo_t *optNodeTopo = (topoInfo_t*)calloc(maxGPUsNode + 1, sizeof(topoInfo_t));

    // find the optimal allocation for each possible number of GPUs
    for(unsigned int nGPUs = 2; nGPUs < maxGPUsNode; nGPUs++){

        // loop over nodes
        for(unsigned int node = 0; node<nNodes; node++){

            /*
            [Assumption 1]. Optimal topology scores depends on GPU groups. Groups
            depend on the number of GPUs per node. A node with 4 GPUs can have
            two affinity groups, GPUs 0 and 1 in a group, and 2 and 3 in the other, 
            or only one group formed by all the GPUs. A node with 6 GPUs can have 
            a group with all the GPUs, 2 groups of 3 GPUs, or 3 groups of 2. Finally,
            a node with 8 GPUs can have 4 groups of 2, 2 groups of 4, or only one group

            [Assumption 2]. Bandwidths and latencies are correlated, so we will consider 
            that a better bandwidth is more important and it also implies that the latency
            is lower

            [Assumption 3]. Multi-node configurations use a network topology connected through
            a given interconnection technology (infiniband, ethernet, ...), so, the optimal
            value in multi-node allocations is always the one that minimizes the latency
            */

            topoInfo_t tmpTopo = findOptInNode(cluster, node, nGPUs);

            if(tmpTopo.BW >= optNodeTopo[nGPUs].BW && tmpTopo.latency <= optNodeTopo[nGPUs].latency){
                optNodeTopo[nGPUs].BW = tmpTopo.BW;
                optNodeTopo[nGPUs].latency = tmpTopo.latency;
            }
        }
    }

    // store the optimal
    cluster->optNodeTopo = optNodeTopo;

    // Inter-node BW is fixed for all multi nodes, and only find the minimum latency
    if(cluster->N > 1){
    
        cluster->interNodeTopo.BW = cluster->interBW[1];
        cluster->interNodeTopo.latency = 999999;

        // find the minimal latency
        for(unsigned int node1 = 0; node1<cluster->N; node1++){

            for(unsigned int node2 = 0; node2<cluster->N; node2++){

                if(node1 == node2) 
                    continue;

                if(cluster->interNodeTopo.latency > cluster->interLatencies[node1, node2]){

                    cluster->interNodeTopo.latency = cluster->interLatencies[node1, node2];
                } 
            }
        }
    }
}

// return the topological information for the allocation
topologyInfo_t getTopologyScore(allocation_t *alloc, cluster_t *cluster){

    topologyInfo_t topoInfo;
    topoInfo.BW = 999999;
    topoInfo.latency = 0;


    for(unsigned int gpu1 = 0; gpu1 < alloc->nGPUs - 1; gpu1++){

        for(unsigned int gpu2 = gpu1 + 1; gpu2 < alloc->nGPUs; gpu2++){

            unsigned int BW, lat;
            unsigned int idGPU1, idGPU2;
            idGPU1 = alloc->gpus[gpu1];
            idGPU2 = alloc->gpus[gpu2];

            // same node
            if(cluster->nodeOfGPU[idGPU1] == cluster->nodeOfGPU[idGPU2]){

                unsigned int gpusNode = cluster->nGPUsPerNode[cluster->nodeOfGPU[idGPU1]];
                BW = cluster->nodeBW[idGPU1 * gpusNode + idGPU2];
                lat = cluster->nodeLatencies[idGPU1 * gpusNode + idGPU2];

                if(BW <= topoInfo.BW && lat >= topoInfo.latency){
                    topoInfo.BW = BW;
                    topoInfo.latency = lat;
                }
            }
            //different nodes
            else{

                unsigned int node1, node2;
                node1 = cluster->nodeOfGPU[idGPU1];
                node2 = cluster->nodeOfGPU[idGPU2];

                BW = cluster->interBW[node1 * cluster->N + node2];
                lat = cluster->interLatencies[node1 * cluster->N + node2];
            
                // BW is the same for all inter-node communications, so it is not necessary to compare
                if(lat >= topoInfo.latency){
                    topoInfo.BW = BW;
                    topoInfo.latency = lat;
                }
            }
        }
    }

    return topoInfo;
}


/* 
    Register resources allocations and deallocations 
*/

void allocateResources(allocation_t *alloc, cluster_t *cluster){

    unsigned int nAllocated = 0;

    // loop over GPUs in the allocation
    for(unsigned int i = 0; i<alloc->nGPUs; i++){

        // in reconfiguration, it is possible to reallocate an already allocated resource, then, use the counter to check for real allocation
        if(cluster->avGPUs[alloc->gpus[i]]){
        
            nAllocated ++;
            cluster->avGPUs[alloc->gpus[i]] = 0; // GPU is not available
            cluster->nAvPerNode[cluster->nodeOfGPU[alloc->gpus[i]]] ++;
        }
    }

    cluster->nAv -= nAllocated;
}

void deallocateResources(allocation_t *alloc, cluster_t *cluster){

    // loop over GPUs in the allocation
    for(unsigned int i = 0; i<alloc->nGPUs; i++){

        cluster->avGPUs[alloc->gpus[i]] = 1; // GPU is again available

        cluster->nAvPerNode[cluster->nodeOfGPU[alloc->gpus[i]]] --;
    }

    cluster->nAv += alloc->nGPUs;
}


/* 
    Helper functions: find available resources sequentially 
*/
allocation_t* findResourcesSequential(unsigned int n, cluster_t *cluster){

    // allocate resources for allocation
    allocation_t *alloc = (allocation_t*)calloc(1, sizeof(allocation_t));
    alloc->nGPUs = n;
    alloc->gpus = (unsigned int*)calloc(n, sizeof(unsigned int));

    // loop over GPUs in the cluster and find the available ones
    unsigned int nAllocated = 0, gpu = 0;
    while(nAllocated < n && gpu < cluster->nGPUs){

        // add GPU to allocation if available
        if(cluster->avGPUs[gpu]){

            alloc->gpus[nAllocated] = gpu;
            nAllocated ++;
        }

        gpu++;
    }

    // no enough resources available, return NULL
    if(nAllocated < n){
        free(alloc->gpus);
        free(alloc);
        return nullptr;
    }

    return alloc;
}

allocation_t* findResourcesBestEffortTopo(unsigned int n, cluster_t *cluster){

    // allocate resources for allocation
    allocation_t *alloc = (allocation_t*)calloc(1, sizeof(allocation_t));
    alloc->nGPUs = n;
    alloc->gpus = (unsigned int*)calloc(n, sizeof(unsigned int));

    // loop over GPUs in the cluster and find the available ones
    unsigned int nAllocated = 0, gpu = 0;
    while(nAllocated < n && gpu < cluster->nGPUs){

        // add GPU to allocation if available
        if(cluster->avGPUs[gpu]){

            alloc->gpus[nAllocated] = gpu;
            nAllocated ++;
        }

        gpu++;
    }

    // no enough resources available, return NULL
    if(nAllocated < n){
        free(alloc->gpus);
        free(alloc);
        return nullptr;
    }

    return alloc;
}

allocation_t* findResourcesOptTopo(unsigned int n, cluster_t *cluster){

    // allocate resources for allocation
    allocation_t *alloc = nullptr;

    // get optimal topological properties
    topologyInfo_t optTopo = cluster->optTopo;

    // try to allocate single-node if possible (optimal)
    if(cluster->maxGPUsNode >= n){

        // loop over nodes and find try to allocate the optimal
        unsigned int node = 0;
        bool found = false;
        while(node < cluster->N && !found){

            unsigned int reqGroup = n;

            // if the node has enough available GPUs, check
            if(cluster->nAvPerNode[node] >= n){

                // get groups size for node
                while(cluster->nGPUsPerNode[node] % reqGroup != 0){
                    reqGroup ++;
                }

                // loop over groups and try to find one with n available gpus
                
                unsigned int group = 0, nGroups = cluster->nGPUsPerNode[node] / reqGroup;
                while(group < nGroups && !found){

                    unsigned int nAllocated = 0;
                    
                    // allocate memory for the allocation_t
                    allocation_t *tmpAlloc = (allocation_t*)calloc(1,sizeof(allocation_t));
                    tmpAlloc->nGPUs = n;
                    tmpAlloc->gpus = (unsigned int*)calloc(n, sizeof(unsigned int));
                    unsigned int i = 0;

                    // loop over the GPUs in the group
                    for(unsigned int gpu = group * reqGroup; gpu < group * reqGroup + reqGroup; gpu ++){

                        // global GPU identifier
                        unsigned int globalGPU = cluster->firstGPUPerNode[node] + group * reqGroup + gpu;
                        if(cluster->avGPUs[globalGPU]){

                            nAllocated ++;
                            tmpAlloc->gpus[i] = globalGPU;
                            i++;
                        }    
                    }

                    if(nAllocated < n){

                        free(tmpAlloc->gpus);
                        free(tmpAlloc);
                        group++;
                        continue;
                    }

                    // get the properties of the allocation
                    topologyInfo_t topoInfo = getTopologyScore(alloc, cluster);

                    // check if it is optimal
                    if(topoInfo.BW != cluster->optNodeTopo[n].BW || topoInfo.latency != cluster->optNodeTopo[n].latency){

                        free(tmpAlloc->gpus);
                        free(tmpAlloc);
                        group++;
                        continue;
                    }

                    // optimal allocation
                    found = true;
                    alloc = tmpAlloc;
                }
            }
            node++;
        }
    }

    // try to allocate the optimal multi-node
    if(cluster->maxGPUsNode < n){

        // required minimum number of nodes
        unsigned int reqNodes = cluster->maxGPUsNode / n;
        while(cluster->maxGPUsNode % reqNodes != 0){

            reqNodes ++;
        }

        // the optimal number of nodes is reqNodes
        // find reqNodes nodes with the minimum latency

        // allocate using the minimum number of nodes
        for(unsigned int node1 = 0; node1 < cluster->N - 1; node1 ++){

            for(unsigned int node2 = node1 + 1; node2 < cluster->N, node2 ++){

                if(cluster->nAvPerNode[node1] + cluster->nAvPerNode[node2] >= n && 
                    cluster->interLatencies[node1 * cluster->N + node2] == cluster->interNodeTopo.latency){

                    // allocate in node sequentially
                    unsigned int nAllocated = 0;
                    
                    // allocate memory for the allocation_t
                    allocation_t *tmpAlloc = (allocation_t*)calloc(1,sizeof(allocation_t));
                    tmpAlloc->nGPUs = n;
                    tmpAlloc->gpus = (unsigned int*)calloc(n, sizeof(unsigned int));

                    // add all GPUs in available in node1
                    for(unsigned int i = 0; i<cluster->nGPUsPerNode[node1]; i++){

                        unsigned int globalGPU = cluster->firstGPUPerNode[node1]+ i; 
                        if(cluster->avGPUs[globalGPU]){

                            tmpAlloc->gpus[nAllocated] = globalGPU;
                            nAllocated++;
                        }
                    }

                    // allocate necessary from second node
                }
            }
        }
    }
    

    return alloc;
}

/* 
    Expansions and shrinkages 
*/

allocation_t* reconfigureResourcesSequential(job_t *job, allocation_t *prevAlloc, unsigned int n, cluster_t *cluster){

    // new resource allocation
    allocation_t *alloc = (allocation_t*)calloc(1, sizeof(allocation_t));
    alloc->nGPUs = n;
    alloc->gpus = (unsigned int*)calloc(n, sizeof(unsigned int));


    unsigned int nAllocated = prevAlloc->nGPUs; // allocated from previous allocation
    unsigned int prevGPUIndex = 0;
    unsigned int gpuIndex = 0;

    // loop over GPUs in the cluster and find the available ones

    if(n > prevAlloc->nGPUs){
    
        for(unsigned int g = 0; g<prevAlloc->nGPUs; g++){

            alloc->gpus[g] = prevAlloc->gpus[g];
        }

        while(nAllocated < n && gpuIndex < cluster->nGPUs){

            // add GPU to allocation if available
            if(cluster->avGPUs[gpuIndex]){

                alloc->gpus[nAllocated] = gpuIndex;
                nAllocated ++;
            }

            gpuIndex++;
        }
    }
    else if(n < prevAlloc->nGPUs){
        
        for(unsigned int i = 0; i < n; i ++){
            
            alloc->gpus[i] = prevAlloc->gpus[i];  
        }
    }

    // no enough resources available, return NULL
    if(nAllocated < n){
        free(alloc->gpus);
        free(alloc);
        return NULL;
    }

    return alloc;
}


/*  
    Possible resource allocation methods:
    - Sequential: GPUs are allocated sequentially, as they are found
    - Topology-aware best-effort: allocation is done topology-aware, but it is not necessarily the optimal placement | launch if enough GPUs are available using the best possible topological placement
    - Topology optimal: launch only if the optimal topological score is achievable for the number of GPUs
*/


/* 
    Resource allocation functions for RIGID jobs. They use the maxR[0] as the resource request of the job 
*/

allocation_t *findAllocation(unsigned int N, cluster_t *cluster, simulationConf_t *simConf){

    allocation_t *alloc = nullptr;
    switch(simConf->schedAllocationPlace){

        case e_SEQUENTIAL:
            alloc = findResourcesSequential(N, cluster);
            break;
        // TODO
        case e_TOPO_BEST_EFFORT:
            alloc = findResourcesBestEffortTopo(N, cluster);
            break;
        case e_TOPO_OPT:
            alloc = findResourcesOptTopo(N, cluster);
            break;
    }

    return alloc;
}


// allocate the minimum number of resources in the range
allocation_t* allocateResourcesRIGID_min(job_t *job, cluster_t *cluster, simulationConf_t *simConf){

    // rigid jobs, use the mean of the first iteration
    unsigned int reqN = job->minR[0];

    // find resources
    return findAllocation(reqN, cluster, simConf);
    
}

allocation_t* allocateResourcesRIGID_min1(job_t *job, cluster_t *cluster, simulationConf_t *simConf){
    
    // rigid jobs, use the mean of the first iteration
    unsigned int reqN = 1;

    // find resources
    return findAllocation(reqN, cluster, simConf);
}

allocation_t* allocateResourcesRIGID_max(job_t *job, cluster_t *cluster, simulationConf_t *simConf){

    // rigid jobs, use the mean of the first iteration
    unsigned int reqN = job->maxR[0];

    // find resources
    return findAllocation(reqN, cluster, simConf);

}

allocation_t* allocateResourcesRIGID(job_t *job, cluster_t *cluster, simulationConf_t *simConf){

    // rigid jobs, use the mean of the first iteration
    unsigned int reqN = job->rigidR[0];

    // find resources
    return findAllocation(reqN, cluster, simConf);

}

// launch using the maximum possible given the availability
allocation_t* allocateResourcesMOLDABLE_max(job_t *job, cluster_t *cluster, simulationConf_t *simConf){

    // [TODO]
    return nullptr;
}

allocation_t* allocateResourcesMOLDABLE_maxNode(job_t *job, cluster_t *cluster, simulationConf_t *simConf){

    // [TODO]
    return nullptr;
}

allocation_t* allocateResourcesTOPO(job_t *job, cluster_t *cluster, simulationConf_t *simConf){

    // [TODO]
    return nullptr;
}


/* 
Reconfigurations related decisions
*/

allocation_t *allocateReconfigurationResources(job_t *job, allocation_t *prevAlloc, unsigned int n, cluster_t *cluster, simulationConf_t *simConf){

    allocation_t *alloc = nullptr;

    switch(simConf->reconfAllocationPlace){

        case e_SEQUENTIAL:
            alloc = reconfigureResourcesSequential(job, prevAlloc, n, cluster);
            break;
        case e_TOPO_BEST_EFFORT:
            //TODO
            break;
        case e_TOPO_OPT:
            //TODO
            break;
    }

    return alloc;
}

allocation_t *rcfExpandShrink(job_t *job, JobQueue *jQueue, cluster_t *cluster, simulationConf_t *simConf){

    allocation_t *alloc = nullptr;
    unsigned int jobGPUs = job->allocation[job->currentIteration].nGPUs;
    
    // expand if utilization is high
    if(jQueue->expandCriteria(job) && jobGPUs < job->maxR[0]){
        
        unsigned int nGPUs = jobGPUs * 2;

        if(cluster->nAv + jobGPUs < nGPUs){
            
            nGPUs = cluster->nAv + jobGPUs;
        }

        if(nGPUs > job->maxR[0])
            nGPUs = job->maxR[0];

        if(nGPUs == jobGPUs)
            return alloc;

        printf("Job %u expanding from %u to %u\n", job->jobId, jobGPUs, nGPUs);
        fflush(stdout);

        // try to allocate resources
        alloc = allocateReconfigurationResources(job, &job->allocation[job->currentIteration], nGPUs, cluster, simConf);
    }
    else if(jQueue->shrinkCriteria(job) && jobGPUs > job->minR[0]){

        unsigned int nGPUs = (unsigned int)((float)jobGPUs / (float)2);

        if(nGPUs < job->minR[0])
            nGPUs = job->minR[0];

        if(nGPUs == jobGPUs)
            return alloc;

        printf("Job %u expanding from %u to %u\n", job->jobId, jobGPUs, nGPUs);
        fflush(stdout);

        // try to allocate resources
        alloc = allocateReconfigurationResources(job, &job->allocation[job->currentIteration], nGPUs, cluster, simConf);
    }

    return alloc;
}

allocation_t *rcfExpand(job_t *job, JobQueue *jQueue, cluster_t *cluster, simulationConf_t *simConf){

    allocation_t *alloc = nullptr;
    unsigned int jobGPUs = job->allocation[job->currentIteration].nGPUs;
    
    // expand if utilization is high
    if(jQueue->expandCriteria(job) && jobGPUs < job->maxR[0]){
        
        unsigned int nGPUs = jobGPUs * 2;

        if(cluster->nAv + jobGPUs < nGPUs){
            
            nGPUs = cluster->nAv + jobGPUs;
        }

        if(nGPUs > job->maxR[0])
            nGPUs = job->maxR[0];

        if(nGPUs == jobGPUs)
            return alloc;

        printf("Job %u expanding from %u to %u (nAv = %u)\n", job->jobId, jobGPUs, nGPUs, cluster->nAv);
        fflush(stdout);

        // try to allocate resources
        alloc = allocateReconfigurationResources(job, &job->allocation[job->currentIteration], nGPUs, cluster, simConf);
    }
    
    return alloc;
}

allocation_t *rcfExpandShrinkMigrate(job_t *job, JobQueue *jQueue, cluster_t *cluster, simulationConf_t *simConf){

    allocation_t *alloc = nullptr;
    
    // TODO
    
    return alloc;
}

allocation_t *rcfExpandShrinkUnlimited(job_t *job, JobQueue *jQueue, cluster_t *cluster, simulationConf_t *simConf){

    allocation_t *alloc = nullptr;
    unsigned int jobGPUs = job->allocation[job->currentIteration].nGPUs;
    
    // expand if utilization is high
    if(jQueue->expandCriteria(job) && cluster->nAv > 0){
        
        // try to double the number of GPUs
        unsigned int nGPUs = jobGPUs * 2;

        if(cluster->nAv + jobGPUs < nGPUs){
            
            nGPUs = cluster->nAv + jobGPUs;
        }

        printf("Job %u expanding from %u to %u\n", job->jobId, jobGPUs, nGPUs);
        fflush(stdout);

        // try to allocate resources
        alloc = allocateReconfigurationResources(job, &job->allocation[job->currentIteration], nGPUs, cluster, simConf);
    }
    else if(jQueue->shrinkCriteria(job) && jobGPUs > 1){

        unsigned int nGPUs = (unsigned int)((float)jobGPUs / (float)2);

        printf("Job %u expanding from %u to %u\n", job->jobId, jobGPUs, nGPUs);
        fflush(stdout);

        // try to allocate resources
        alloc = allocateReconfigurationResources(job, &job->allocation[job->currentIteration], nGPUs, cluster, simConf);
    }

    return alloc;
}

allocation_t *rcfExpandUnlimited(job_t *job, JobQueue *jQueue, cluster_t *cluster, simulationConf_t *simConf){

    allocation_t *alloc = nullptr;
    unsigned int jobGPUs = job->allocation[job->currentIteration].nGPUs;
    
    // expand if utilization is high
    if(jQueue->expandCriteria(job) && cluster->nAv > 0){
        
        // try to double the number of GPUs
        unsigned int nGPUs = jobGPUs * 2;

        printf(" nGPUs = %u, jobGPUs = %u, nAv = %u\n", nGPUs, jobGPUs, cluster->nAv);

        if(cluster->nAv + jobGPUs < nGPUs){
            
            nGPUs = cluster->nAv + jobGPUs;
        }

        printf("Job %u expanding (expand unlimited) from %u to %u\n", job->jobId, jobGPUs, nGPUs);
        fflush(stdout);

        // try to allocate resources
        alloc = allocateReconfigurationResources(job, &job->allocation[job->currentIteration], nGPUs, cluster, simConf);
    }
    
    return alloc;
}


allocation_t *rcfExpandShrinkMigrateUnlimited(job_t *job, JobQueue *jQueue, cluster_t *cluster, simulationConf_t *simConf){

    allocation_t *alloc = nullptr;
    
    // TODO
    
    return alloc;
}