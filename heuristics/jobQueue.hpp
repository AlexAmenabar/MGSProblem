#pragma once


#include "libMGSP.hpp"
#include "queue.hpp"

/* 
This file just defines and implements the job queue general class and specific policy related classes, where queues are ordered according the
the SCHED or RECONF policy when inserting elements
*/

class JobQueue : public LinkedList<job_t*> {

public:

    allocation_t* (*schedAllocator)(job_t*,cluster_t*,simulationConf_t*);
    allocation_t* (*reconfAllocator)(job_t*, JobQueue*, cluster_t*,simulationConf_t*);

    void addElement(Node<job_t*> *node) override {

        LinkedList::addElement(node);
    }

    void addElementAfter(Node<job_t*> *node, Node<job_t*> *prev){

        Node<job_t*> *next = prev->next;

        prev->next = node;
        node->prev = prev;
        node->next = nullptr;
        
        // it is the last
        if(!next) 
            last = node;

        if(next){

            next->prev = node;
            node->next = next;
        }
        
    }

    void addElementBefore(Node<job_t*> *node, Node<job_t*> *next){

        Node<job_t*> *prev = next->prev;

        next->prev = node;
        node->next = next;
        node->prev = nullptr;
        
        if(!prev)
            first = node;

        if(prev){

            prev->next = node;
            node->prev = prev;
        }
    }

    bool removeJob(job_t* job) {

        if(N == 0)
            return false;

        Node<job_t*> *jobNode = first;

        while(jobNode && jobNode->data->jobId != job->jobId){

            jobNode = jobNode->next;
        }

        if(jobNode)
            removeElement(jobNode);

        return jobNode != nullptr;
    }

    Node<job_t*>* findAndRemoveElement(job_t *job){

        printf(" Number of jobs in the queue = %zu. Looking for %zu\n", N, job->jobId);
        fflush(stdout);
        
        if(N == 0)
            return nullptr;

        Node<job_t*>* jobNode = getFirst();      
        while(jobNode){

            printf(" -- Job node = %zu\n", jobNode->data->jobId);
            fflush(stdout);
            if(jobNode->data->jobId == job->jobId){ // is it possible to use pointers here? It should be

                printf(" JOB FOUND!!!\n");
                removeElement(jobNode);
                return jobNode;
            }
                
            jobNode = jobNode->next;
        }

        return nullptr;
    }

    // add a element to the queue following the queue policy
    virtual void addElementPolicy(Node<job_t*> *node) = 0;
    
    allocation_t* allocationPolicy(Node<job_t*> *node, cluster_t *cluster, simulationConf_t *simConf) {

        job_t *job = node->data;
        allocation_t *alloc = schedAllocator(job, cluster,simConf);

        return alloc;
    }

    virtual void schedule(EventQueue *evQueue, unsigned int t, JobQueue *pQueue, JobQueue *rQueue, cluster_t *cluster, simulationConf_t *simConf) {

        // get first node
        Node<job_t*> *node = pQueue->getElementByIndex(0);

        printf(" >> Scheduler invoqued!\n");

        // loop while jobs are launched or there are jobs in the launch window
        bool launched = true;
        unsigned int jobIndex = 0;
        while(node && launched){

            printf(" >>> Allocating resources for job %zu...", node->data->jobId);

            // try to allocate resources 
            allocation_t *alloc = pQueue->schedAllocator(node->data, cluster, simConf);

            // if there exists a possible allocation, allocate and launch job
            if(alloc){
            
                printf(" >>> Allocation found!\n");
                
                // register allocation in the cluster
                allocateResources(alloc, cluster);

                // register allocation start time
                alloc->sAlloc = t;

                // get job from node
                job_t *job = node->data;

                // link allocation and job
                alloc->job = job;
                job->allocation[job->currentIteration] = *(alloc);
                
                // indicate job started running (current time step + delay)
                job->ePending = t;// + cluster->delay;
                job->sRunning = t;// + cluster->delay;

                // create launch job event
                Node<event_t*>* eventNode = (Node<event_t*>*)calloc(1,sizeof(Node<event_t*>));
                eventNode->data = createEvent(job, LAUNCH_JOB, t);//+ cluster->delay); // job is launched instantaneously
                addEventToQueue(evQueue, eventNode);

                // remove job from pending queue
                // the job will be added to the running queue when the event is processed
                pQueue->removeElementByIndex(jobIndex);
            }
            else{

                printf(" >>> No feasible allocation found!\n");
                launched = false;
                jobIndex++; 
            }

            // get next pending job
            node = pQueue->getElementByIndex(jobIndex);
        }
    }

    virtual void reconfigure(EventQueue *evQueue, unsigned int t, JobQueue *rQueue, JobQueue *fQueue, cluster_t *cluster, simulationConf_t *simConf){

        // get first node
        Node<job_t*> *node = rQueue->getElementByIndex(0);
        printf(" >> Reconfigurator invoqued!\n");

        // loop over running jobs
        unsigned int jobIndex = 0;
        while(node){ //&& !node->data->rcf) { //&& (reconfigured || jobCounter < nWindow) && !node->data->rcf){

            if(!node->data->rcfSched){
                
                printf(" >>> Analysing feasible reconfigurations for job %zu...\n", node->data->jobId);

                // try to find allocation
                allocation_t *alloc = rQueue->reconfAllocator(node->data, rQueue, cluster, simConf);

                // schedule reconfiguration
                if(alloc){
                
                    printf(" >>> Feasible reconfiguration found!\n");

                    // register allocation in the cluster state
                    allocateResources(alloc, cluster);

                    // register allocation start time
                    alloc->sAlloc = t;

                    // get job from node
                    job_t *job = node->data;
                    job->rcfSched = true; // reconfiguration scheduled, the job does not know about this yet

                    // link allocation and job
                    alloc->job = job;

                    // create reconfiguration notifification event
                    Node<event_t*>* eventNode = (Node<event_t*>*)calloc(1,sizeof(Node<event_t*>));
                    eventNode->data = createEvent(job, NOTIFY_RECONF, t);// + cluster->delay);
                    addEventToQueue(evQueue, eventNode);

                    // copy allocation for next allocation
                    job->allocation[job->currentIteration + 1] = (*alloc);
                }
            }

            jobIndex ++;
            node = rQueue->getElementByIndex(jobIndex);
        }
    }

    // move to utilization queue
    virtual bool expandCriteria(job_t *job) {

        // monitored data
        if(!job->monitored)
            return false;

        float u, c;
        u = job->u;
        c = job->c;
        
        return u * 100.0 >= 85;
    }

    virtual bool shrinkCriteria(job_t *job) {

        // monitored data
        if(!job->monitored)
            return false;

        float u, c;
        u = job->u;
        c = job->c;
        
        return u * 100.0 <= 60;
    }

    virtual bool migrateCriteria(job_t *job) {

        // monitored data
        if(!job->monitored)
            return false;

        return false;

        float u, c;
        u = job->u;
        c = job->c;

        //return localScore < 1.0;
    }
};


// Windowed FCFS: order jobs following the FCFS policy, where jobs are grouped in windows of W jobs which can be scheduled in any order
class JobQueueFCFS: public JobQueue {
public:

    // FCFS: add at the end
    void addElementPolicy(Node<job_t*>* node) override {

        // add element at the end of the queue
        addElement(node);
    }
};

class JobQueueUtil: public JobQueue {
public:

    void addElementPolicy(Node<job_t*>* node) override {

        // if job is not monitored or the list is empty, just add the job
        if(N == 0 || !node->data->monitored){
            
            addElement(node);
            //printUtilizations();
            return;
        }

        // find the position to add the job
        Node<job_t*>* qNode = getFirst(); 
        while(qNode->next && qNode->data->monitored && node->data->u < qNode->data->u)
            qNode = qNode->next;

        // add node after or before node qnode
        if(qNode->data->monitored && node->data->u <= qNode->data->u)
            addElementAfter(node, qNode);
        else if(!qNode->data->monitored || node->data->u > qNode->data->u)
            addElementBefore(node,qNode);
        N++;

        //printUtilizations();
    }

    void printUtilizations(){
     
        printf("In print utilizations (N=%zu)\n", N);
        fflush(stdout);
        Node<job_t*>* node = getFirst(); 
        while(node){
            if(node->data->monitored)
                printf("%zu (%f) ", node->data->jobId, node->data->u);
            else 
                printf("%zu (NOP) ", node->data->jobId);
            node = node->next;
        }
        printf("\n");
    }
};

class JobQueueComm: public JobQueue {
public:

    void addElementPolicy(Node<job_t*>* node) override {

        // if job is not monitored or the list is empty, just add the job
        if(N == 0 || !node->data->monitored){
            addElement(node);
            //printNet();
            return;
        }

        // find the position to add the job
        Node<job_t*>* qNode = getFirst(); 
        while(qNode->next && qNode->data->monitored && node->data->c < qNode->data->c)
            qNode = qNode->next;

        // add node after or before node qnode
        if(qNode->data->monitored && node->data->c <= qNode->data->c)
            addElementAfter(node, qNode);
        else if(!qNode->data->monitored || node->data->c > qNode->data->c)
            addElementBefore(node,qNode);
        N++;

        //printNet();
    }

    void printNet(){
     
        printf("In print utilizations (N=%zu)\n", N);
        fflush(stdout);
        Node<job_t*>* node = getFirst(); 
        while(node){
            if(node->data->monitored)
                printf("%zu (%f) ", node->data->jobId, node->data->c);
            else 
                printf("%zu (NOP) ", node->data->jobId);
            node = node->next;
        }
        printf("\n");
    }
};

class JobQueueLocality: public JobQueue {
public:

    void addElementPolicy(Node<job_t*>* node) override {

        // if job is not monitored or the list is empty, just add the job
        if(N == 0 || !node->data->monitored){
            addElement(node);
            return;
        }

        // find the position to add the job
        Node<job_t*>* qNode = getFirst(); 
        while(qNode->next && qNode->data->monitored && node->data->l < qNode->data->l)
            qNode = qNode->next;

        // add node after or before node qnode
        if(qNode->data->monitored && node->data->l <= qNode->data->l)
            addElementAfter(node, qNode);
        else if(!qNode->data->monitored || node->data->l > qNode->data->l)
            addElementBefore(node,qNode);
        N++;
    }
};


class JobQueueWLocality: public JobQueue {
public:

    void addElementPolicy(Node<job_t*>* node) override {

        // if job is not monitored or the list is empty, just add the job
        if(N == 0 || !node->data->monitored){
            addElement(node);
            return;
        }

        // find the position to add the job
        Node<job_t*>* qNode = getFirst(); 
        while(qNode->next && qNode->data->monitored && node->data->wl < qNode->data->wl)
            qNode = qNode->next;

        // add node after or before node qnode
        if(qNode->data->monitored && node->data->wl <= qNode->data->wl)
            addElementAfter(node, qNode);
        else if(!qNode->data->monitored || node->data->wl > qNode->data->wl)
            addElementBefore(node,qNode);
        N++;
    }
};

class JobQueueUWL: public JobQueue {
public:

    void addElementPolicy(Node<job_t*>* node) override {

        // if job is not monitored or the list is empty, just add the job
        if(N == 0 || !node->data->monitored){
            addElement(node);
            return;
        }

        // find the position to add the job
        Node<job_t*>* qNode = getFirst(); 
        while(qNode->next && qNode->data->monitored && node->data->uwl < qNode->data->uwl)
            qNode = qNode->next;

        // add node after or before node qnode
        if(qNode->data->monitored && node->data->uwl <= qNode->data->uwl)
            addElementAfter(node, qNode);
        else if(!qNode->data->monitored || node->data->uwl > qNode->data->uwl)
            addElementBefore(node,qNode);
        N++;
    }
};


class JobQueueUtilNet: public JobQueue {
public:

    void addElementPolicy(Node<job_t*>* node) override {

        ;
    }
};

class JobQueueNOP: public JobQueue {
public:

    // FCFS: add at the end
    void addElementPolicy(Node<job_t*>* node) override {

        // add element at the end of the queue
        addElement(node);
    }

    void schedule(EventQueue *evQueue, unsigned int t, JobQueue *pQueue, JobQueue *rQueue, cluster_t *cluster, simulationConf_t *simConf) override {
        
        ;
    }

    void reconfigure(EventQueue *evQueue, unsigned int t, JobQueue *rQueue, JobQueue *fQueue, cluster_t *cluster, simulationConf_t *simConf) override {
        
        ;
    }
};


// initialize 
JobQueue* initSchedQueue(simulationConf_t *simConf);

// reconfiguration policies (queue orderings)
JobQueue* initReconfQueue(simulationConf_t *simConf);
