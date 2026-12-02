
#include <cstdio>
#include <cstdlib>
#include "libMGSP.hpp"
#include "jobQueue.hpp"

// store allocated GPUs
static void writeGPUList(FILE *file, allocation_t *alloc){
    for(unsigned int i = 0; i < alloc->nGPUs; i++){

        if(i > 0)
            fprintf(file, ";");

        fprintf(file, "%u", alloc->gpus[i]);
    }
}


void writeSimulationResults(const char *allocationFilename, const char *summaryFilename, const char *reconfAllocationFilename, JobQueue *fQueue, unsigned int makespan){
    
    FILE *allocFile = fopen(allocationFilename, "w");

    if(!allocFile){

        perror("Could not open allocation results file");
        return;
    }

    FILE *reconfAllocFile = fopen(reconfAllocationFilename, "w");

    if(!reconfAllocFile){

        perror("Could not open reconfiguraiton allocation results file");
        return;
    }

    FILE *summaryFile = fopen(summaryFilename, "w");

    if(!summaryFile){

        perror("Could not open simulation summary file");
        fclose(allocFile);
        return;    
    }

    /* Header */
    fprintf(allocFile,"job_id,iteration,start,end,duration,n_gpus,gpus,util,throughput\n");
    fprintf(reconfAllocFile,"job_id,iteration,start,end,duration,n_gpus,gpus\n");


    /* Traverse all finished jobs and store the allocations */
    // also compute different metrics such as Average Response Time (AF), Average Bounded Slowdown (BSLD) and Average wait time (AW), AR
    Node<job_t*> *node = fQueue->getFirst();

    double AF = 0.0, BSLD = 0.0, AW = 0.0, AR = 0.0;

    while(node){

        job_t *job = node->data;

        unsigned int runTime = job->eRunning - job->sRunning;
        unsigned int waitTime = job->ePending - job->sPending;
        
        // compute metrics
        AF += (double)(job->eRunning - job->sPending);
        AW += (double)waitTime;
        AR += (double)runTime;
        BSLD += std::max(1.0, AF / std::max(AR, 10.0));

        printf("Start pending = %u, end running = %u, turn = %u (%lf)\n", 
            job->sPending, job->eRunning, job->eRunning - job->sPending, (double)job->eRunning - job->sPending);

        for(unsigned int i = 0; i < job->currentIteration; i++){

            allocation_t *alloc = &job->allocation[i];

            /*
             * Ignore iterations that were never allocated.
             *
             * This assumes that start == end means that the
             * allocation was not used.
             */
            if(alloc->nGPUs == 0)
                continue;

            //fprintf(allocFile,"%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,\"",job->jobId, i, alloc->sIt, alloc->eIt, alloc->eIt - alloc->sIt, alloc->sAlloc, alloc->eAlloc, alloc->eAlloc - alloc->sAlloc, alloc->nGPUs);
            fprintf(allocFile,"%zu,%zu,%zu,%zu,%zu,%zu,\"",job->jobId, i, alloc->sIt, alloc->eIt, alloc->eIt - alloc->sIt, alloc->nGPUs);
            writeGPUList(allocFile, alloc);
            fprintf(allocFile,"\",%zu,%zu\n", alloc->util, alloc->throughput);



            allocation_t *reconfAlloc = &job->reconfAllocation[i];

            /*
             * Ignore iterations that were never allocated.
             *
             * This assumes that start == end means that the
             * allocation was not used.
             */
            if(reconfAlloc->nGPUs == 0)
                continue;

            //fprintf(reconfAllocFile,"%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,\"",job->jobId, i, reconfAlloc->sIt, reconfAlloc->eIt, reconfAlloc->eIt - reconfAlloc->sIt, reconfAlloc->sAlloc, reconfAlloc->eAlloc, reconfAlloc->eAlloc - reconfAlloc->sAlloc, reconfAlloc->nGPUs);
            fprintf(reconfAllocFile,"%zu,%zu,%zu,%zu,%zu,%zu,\"",job->jobId, i, reconfAlloc->sIt, reconfAlloc->eIt, reconfAlloc->eIt - reconfAlloc->sIt, reconfAlloc->nGPUs);

            writeGPUList(reconfAllocFile, reconfAlloc);
            fprintf(reconfAllocFile,"\"\n");
        }

        node = node->next;
    }

    
    printf("AF %lf, N = %u, div = %lf, %f\n", AF, fQueue->getN(), AF / (double)fQueue->getN(), AF / (double)fQueue->getN());

    AF /= (double)fQueue->getN();
    AR /= (double)fQueue->getN();
    AW /= (double)fQueue->getN();
    BSLD /= (double)fQueue->getN();


    /* Summary */

    fprintf(summaryFile, "makespan,AF,AR,AW,BSLD\n");
    fprintf(summaryFile, "%u,%lf,%lf,%lf,%lf\n", makespan, AF,AR,AW,BSLD);


    fclose(allocFile);
    fclose(summaryFile);
}