#include "libMGSP.hpp"
#include "queue.hpp"
#include "eventQueue.hpp"
#include "jobQueue.hpp"
#include "IO.hpp"

event_t* createEvent(job_t *job, EVENT_ENUM eventEnum, unsigned int t){

    // allocate memory for event structure
    event_t *event = (event_t*)calloc(1,sizeof(event_t));

    // initialize event 
    event->job = job;
    event->eventEnum = eventEnum;
    event->t = t;

    // return event
    return event;
}

void addEventToQueue(EventQueue *evQueue, Node<event_t*> *event){

    evQueue->addElementByTimeStep(event);
}


event_t* createMonitorEvent(job_t *job, EVENT_ENUM eventEnum, unsigned int t, jobMonitor_t *jobMonitor){

    // allocate memory for event structure
    event_t *event = (event_t*)calloc(1,sizeof(event_t));

    // initialize event 
    event->job = job;
    event->eventEnum = eventEnum;
    event->t = t;

    event->jobMonitor = jobMonitor;

    // return event
    return event;
}

void printEvent(event_t *event){

    printf(" >> [Event] Job id: %u | Job priority: %u | Time step: %u | Enum: ", event->job->jobId, event->job->workflow->priority, event->t);

    switch(event->eventEnum){
        case 0: {
            printf("ARRIVAL");
            break;
        }
        case 1: {
            printf("END");
            break;
        }
        case 2: {
            printf("END_IT");
            break;
        }
        case 3: {
            printf("END_RCF");
            break;
        }
        case 4:{ 
            printf("JOB_INFO (%f, %f)", event->jobMonitor->u * 100, event->jobMonitor->c);
            break;
        }
        case 5: {
            printf("LAUNCH_JOB");
            break;
        }
        case 6: {
            printf("NOTIFY_RECONF");
            break;
        }
        case 7: {
            printf("NOTIFY_RECONF_FINISHED");
            break;
        }
        case 8: {
            printf("NOTIFY_END_JOB");
            break;
        }
    }
    printf("\n");
}


bool processEventsTimeStep(EventQueue *evQueue, unsigned int t, JobQueue *pQueue, JobQueue *rQueue, JobQueue *fQueue, cluster_t *cluster, simulationConf_t *simConf){

    // get first node in the queue
    Node<event_t*> *eventNode = evQueue->getElementByIndex(0);
    bool p = false;

    // process while the time step of the event is the same of t 
    printf("\n==================\n > Processing events at time step %zu\n", t);
    while(eventNode && eventNode->data->t == t){

        // get event from node
        event_t *event = eventNode->data;
        printEvent(event);

        // process event
        bool r = processEvent(event, evQueue, pQueue, rQueue, fQueue, cluster, simConf);

        // keep true if p is already true
        p = p | r;

        // remove first node from the queue and get the next
        evQueue->removeElementByIndex(0);
        eventNode = evQueue->getElementByIndex(0);
    }

    printf(" >> Remaining events:\n");
    evQueue->printEvents();
    printf("\n");
    fflush(stdout);

    return p;
} 

bool processEvent(event_t *event, EventQueue *evQueue, JobQueue *pQueue, JobQueue *rQueue, JobQueue *fQueue, cluster_t *cluster, simulationConf_t *simConf){

    switch(event->eventEnum){

        /* job reaches to the system */
        case ARRIVAL: {

            // create job node
            Node<job_t*> *jobNode = (Node<job_t*>*)calloc(1,sizeof(Node<job_t*>));
            jobNode->data = event->job; 
            
            // job is pending and pending start time
            jobNode->data->sPending = event->t;

            // add the job to the pending queue
            pQueue->addElementPolicy(jobNode);

            // invoque scheduler
            return true;
            break;
        }
        /* Job starts execution */
        case LAUNCH_JOB: {

            Node<job_t*> *node = (Node<job_t*>*)calloc(1, sizeof(Node<job_t*>));

            // get job from event
            job_t *job = event->job;
            node->data = job;

            // launchJob: create end event and allocate resources
            launchJob(evQueue, event->t, job, cluster, simConf);
                
            // add the job to the running queue
            if(job->mal)
                rQueue->addElementPolicy(node);

            return false;
            break;
        }
        /* Job iteration finished execution */
        case END_IT: {

            // get event job
            job_t *job = event->job;
            
            // register iteration end time step
            job->allocation[job->currentIteration].eIt = event->t;

            // check whether there is a pending reconfiguration
            if(job->rcf){

                // reconfigure job
                reconfigureJob(evQueue, event->t, job, cluster, simConf);
            }
            else{

                // update iteration
                job->currentIteration ++;
                
                // next iteration keeps the same allocation
                job->allocation[job->currentIteration] = job->allocation[job->currentIteration-1];
                
                // launch next iteration
                launchJob(evQueue, event->t, job, cluster, simConf);
            }

            return false;
            break;
        }
        /* Job finished execution */
        case END: {

            // allocate memory for job node
            Node<job_t*> *jobNode = (Node<job_t*>*)calloc(1,sizeof(Node<job_t*>));

            // associate to event job
            jobNode->data = event->job; 

            // get job
            job_t *job = event->job;
            
            // notify job finished (cluster delay)
            Node<event_t*>* eventNode = (Node<event_t*>*)calloc(1,sizeof(Node<event_t*>));
            eventNode->data = createEvent(job, NOTIFY_END_JOB, event->t);// + cluster->delay);
            evQueue->addElementByTimeStep(eventNode);

            // do not invoque the scheduler
            return false;
            break;
        }
        case END_RECONF: {

            // job finished reconfiguration, so move to the next iteration
            job_t *job = event->job;

            // if job already finished, cancel the reconfigurationç
            // a reconfiguration can be scheduled during the last iteration, so cancel

            // notify reconfiguration finished (cluster delay)
            Node<event_t*>* eventNode = (Node<event_t*>*)calloc(1,sizeof(Node<event_t*>));
            eventNode->data = createEvent(job, NOTIFY_RECONF_FINISHED, event->t);// + cluster->delay);
            evQueue->addElementByTimeStep(eventNode);
    
            // register reconfiguration end time
            job->reconfAllocation[job->currentIteration].eIt = event->t;            

            // move to the next iteration
            job->currentIteration ++;
            job->rcf = false;

            // launch iteration
            launchJob(evQueue, event->t, job, cluster, simConf);

            // do not invoque the scheduler
            return false;
            break;
        }
        /* Scheduler receives the notification that job finished */
        case NOTIFY_RECONF_FINISHED: {

            // get job
            job_t *job = event->job;

            // deallocate resources
            deallocateResources(&job->allocation[job->currentIteration-1], cluster);
            
            // register reconfiguration allocation end time step
            job->allocation[job->currentIteration-1].eAlloc = event->t;

            // allocate resources to ensure we didn't deallocate current resources
            // in previous deallocation
            allocateResources(&job->allocation[job->currentIteration], cluster);

            // scheduler now knows that reconfiguration finished
            job->rcfSched = false;
            job->monitored = false; // monitorization data is not valid anymore

            // reconfiguration related allocation end
            job->reconfAllocation[job->currentIteration].eAlloc = event->t;
      
            // invoque scheduler
            return true;
            break;
        }
        case NOTIFY_END_JOB: {

            // get job
            job_t *job = event->job;
            Node<job_t*> *jobNode = (Node<job_t*>*)calloc(1,sizeof(Node<job_t*>)); 
            jobNode->data = job;

            // register job end time
            job->eRunning = event->t;
            job->allocation[job->currentIteration].eIt = event->t;

            // deallocate resources of the current iteration
            deallocateResources(&job->allocation[job->currentIteration], cluster);
            
            // if job had a programmed reconfiguration, deallocate more resources
            if(job->rcfSched)
                deallocateResources(&job->allocation[job->currentIteration + 1], cluster);

            // take the job from finished jobs queue
            if(job->mal)
                rQueue->removeJob(job);
            fQueue->addElement(jobNode);

            // update iteration
            job->currentIteration ++;

            return true;
            break;
        }
        /* Job monitor data reach to the scheduler */
        case JOB_INFO: {

            // get job associated to the event
            job_t *job = event->job;

            // get job monitor from event
            jobMonitor_t *jobMonitor = event->jobMonitor;

            // job monitored
            if(!job->monitored) 
                job->monitored = true;

            // move monitorization data from job monitor structure to the job structure
            job->tMonitor = event->t;
            job->u = jobMonitor->u;
            job->c = jobMonitor->c;
            job->l = jobMonitor->l;

            // update the maximum registered 
            if(job->c > cluster->maxM)
                cluster->maxM = job->c;

            // compute metrics dependant on previous metrics
            job->wl = (job->c + job->l) / 2;
            job->uwl = (job->c + job->l + job->u) / 3;

            // find job in the running queue
            Node<job_t*>* jobNode = rQueue->findAndRemoveElement(job);
            
            // if job found, add it again to the running queue, in the new position
            if(jobNode)
                rQueue->addElementPolicy(jobNode);

            // invoque scheduler
            return true;
            break;
        }
        /* Reconfiguration notification reaches to the job */
        case NOTIFY_RECONF: {

            // get job
            job_t *job = event->job;
            job->rcf = true; // reconfiguration flag activated for job

            // do not invoque the scheduler
            return false;
            break;
        }
        /* Batch end time step, collect batch metrics */
        case BATCH: {

            // collect batch data
            

            // check if simulation end
            simConf->currentBatch ++;
            if(simConf->currentBatch == simConf->nBatches){

                writeSimulationResults(simConf->f1, simConf->f2, simConf->f3, fQueue, simConf->makespan);
                printf(" > All batches executed succesfully!\n");
                fflush(stdout);
                exit(0);
            }

            // create batch event and add to the queue
            Node<event_t*>* eventNode = (Node<event_t*>*)calloc(1,sizeof(Node<event_t*>));
            eventNode->data = createEvent(nullptr, BATCH, event->t + simConf->batchTimeSteps);// + cluster->delay);
            evQueue->addElementByTimeStep(eventNode);

            return false;
            break;
        } 
    }
    
    return false;
}
