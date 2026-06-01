#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include "joblist.h"
#include "try.h"
#include <fcntl.h>
#include <signal.h>

#define PROMPT "$ "

static char *readCmdLine(void) {
  fprintf(stderr, "%s", PROMPT);
  char *result = NULL;
  size_t len = 0;
  if (getline(&result, &len, stdin) == -1) {
    fprintf(stderr, "\n");
    free(result);
    result = NULL;
  }
  else {
    len = strlen(result);
    if (len > 0 && result[len - 1] == '\n') {
      result[len - 1] = '\0';
    }
  }
  return result;
}


void exercice1(char **array){
  switch (try(fork()))
  {
  case 0:
    try(execvp(array[0] , array));
    break;
  
  default:;
    int wstatus;
    try(wait(&wstatus));
    break;
  }
}

void exercice2(char **array , bool bg){

  pid_t pid;
  switch (pid = try(fork()))
  {
  case 0:
    try(execvp(array[0] , array));
    break;
  
  default:;
    int wstatus;
    if(bg)
      try(waitpid(pid , &wstatus , WNOHANG));
    else 
      try(waitpid(pid , &wstatus,0));
    break;
  }
}

int builtinCD(int argc, char **argv){

  if(argc == 1){
    char * path = getenv("HOME");
    if(!path)
      return 0;
    try(chdir(path));
    printf("%s\n",path);
    return 1;
  }
  char buf[1024];
  try(chdir(argv[1]));
  char * path = getcwd(buf , sizeof(buf));
  printf("%s\n",path);
  return 1;
}


void bultinExit(int argc , char **array , int codeRetourDernierCom){
  if(argc == 1){
    exit(codeRetourDernierCom);
  }
    
  int number = atoi(array[1]);
  exit(number);
}



void printProcessus(Job * job,ProcList * proclist){
    for (; proclist->head; proclist->head = proclist->head->next)
    {
      char * state = (job->jobstate ==RUNNING)? "running" : (job->jobstate == TERMINATED)? "terminé" : "stoppé";
      printf("[%d] %s %s\n" , job->id , state , job->cmdLine);
      fflush(stdout);
    }
    
}

void printJobs(JobList * joblist){
  if(!joblist)
    return;
  for (; joblist->head; joblist->head = joblist->head->next)
  {
    printProcessus(joblist->head, joblist->head->pipeline);
  }
  
}

void redirectionInputOutput(char *redin, char *redout , bool append){
  if(redin){
    int fd = try(open(redin , O_RDONLY| O_CREAT));
    try(dup2(fd , STDIN_FILENO));
    try(close(fd));
  }
  if(!append && redout){
    int fd = try(open(redout , O_WRONLY|O_CREAT | O_TRUNC , 0644));
    try(dup2(fd , STDOUT_FILENO));
    try(close(fd));

  }
  if(append && redout){
    int fd = try(open(redout , O_WRONLY|O_CREAT | O_APPEND , 0644));
    try(dup2(fd , STDOUT_FILENO));
    try(close(fd));
  }
}




void miseEnAvantPlan(JobList * joblist,int argc , char ** array){
  int id;
  Job * job = joblist->head;
  if(argc > 1 ){
      id = atoi(array[1]+1);
      job = getJobByIdFromList(id, joblist);

  }
  
    
  
  if(job){
      pid_t pid = job->pipeline->head->pid;

      pid_t pgid = getpgid(pid);
      signal(SIGTTOU, SIG_IGN);
      try(tcsetpgrp(STDIN_FILENO , pgid));
      signal(SIGTTOU, SIG_DFL);
      try(kill(-pgid , SIGCONT));
      tcsetpgrp(0, getpgrp());

    }
}


void commandeIntegrer(JobList *joblist,int argc , char **array , int codeRetourDernierCom){
  if(!strcmp(array[0] , "pwd"))
    return ;
  if(!strcmp(array[0] , "cd")){
    exit(builtinCD(argc, array));
    return ;
  }
  if(!strcmp(array[0] , "exit")){
    bultinExit(argc , array,codeRetourDernierCom);
    return ;
  }
  if(!strcmp(array[0] , "jobs")){
    printJobs(joblist);
    exit(EXIT_SUCCESS);
    return ;
  }
  if(!strcmp(array[0] , "fg")){
    miseEnAvantPlan(joblist,argc , array);
   
    return;
  }
  if(!strcmp(array[0] , "bg")){
    miseEnAvantPlan(joblist,argc , array);
    return;
  }

  try(execvp(array[0] , array));
  
  
 
  

}

int changeStatusExitParent(int wstatus){
  if(WIFSIGNALED(wstatus))
    return 128 + WTERMSIG(wstatus);
  
  return WEXITSTATUS(wstatus);
}


void updateStateProcessus(Job **job,ProcList * proclist){
  int nbterminer = 0 , nbelement = 0;
  bool running = false;

  for (;proclist->head ; proclist->head = proclist->head->next)
  {
    int wstatus;
    pid_t pid = waitpid(proclist->head->pid ,&wstatus,WNOHANG );
    if(pid == -1)
      nbterminer++;
    else{
      nbterminer = (WIFEXITED(wstatus))? nbterminer + 1 : nbterminer;
      running = (!WIFEXITED(wstatus))? true : running;

    }
    nbelement++;
    
  }
  
  if(nbterminer == nbelement)
    (*job)->jobstate = TERMINATED;
  else if(nbterminer != nbelement && running)
    (*job)->jobstate = RUNNING;
  else
    (*job)->jobstate = STOPPED;

}

void updateStateJoblistProcessus(JobList *joblist,Job* job){
  if(!strcmp(job->pipeline->head->args->array[0] , "jobs")){
    for (;joblist->head ; joblist->head = joblist->head->next)
    {
      updateStateProcessus(&joblist->head,joblist->head->pipeline);
      if(joblist->head->jobstate == TERMINATED)
        remJobFromList(joblist->head , joblist);
    }
    
  }
  else{
    if(strcmp(job->pipeline->head->args->array[0] , "fg") &&   strcmp(job->pipeline->head->args->array[0] , "bg"))
      addJobToListHead(job , joblist);
  }
    
  
}
void restaurerSignaux();

void creeGroupEnfant(pid_t enfant ,pid_t groupeParent, bool mode){
  if(mode){
    //mode interactif
    restaurerSignaux();
    setpgid(enfant , enfant);
  }
  else
    setpgid(enfant , groupeParent);

  
  

}

void creeGroupParent(pid_t enfant , pid_t groupeParent , bool mode){
  if(mode)
    setpgid(enfant , enfant);
  
  else
    setpgid(enfant , groupeParent);
}
void ignorerSignaux();

void restaurerAvantPlanEnfant(int wstatus , pid_t groupParent , bool mode){
  if(mode && (WIFEXITED(wstatus) || WIFSTOPPED(wstatus)|| WIFSIGNALED(wstatus))){
    ignorerSignaux();
    try(tcsetpgrp(STDIN_FILENO , groupParent));

  }
}

void suppressionProcessusFG(JobList * jobList , Job * job){
  char * command = job->pipeline->head->args->array[0];
  int argc = job->pipeline->head->args->size;
  if(!strcmp(command , "fg") && argc == 1){
    Job * last = jobList->head;
    if(!last)
      return;
    int status;
    try(waitpid(-last->pipeline->head->pid , &status , WUNTRACED));
    remJobFromList(last , jobList);
    

  }
}

int exercice5(JobList *joblist,Job *job,int argc,char **array , bool bg , char *redin , char *redout , bool append , int dernierCodeRetour , bool mode){
  pid_t pid;
  int statusExit = dernierCodeRetour;

  switch (pid = try(fork()))
  {
  case 0:
    
    redirectionInputOutput(redin , redout , append);
    creeGroupEnfant(0,getpgid(getppid()),mode);
    commandeIntegrer(joblist,argc,array ,statusExit);
    
    break;
  
  default:;
    int wstatus;
    creeGroupParent(pid , getpgid(getppid()) ,mode);
    suppressionProcessusFG(joblist , job);
    if(bg)
      try(waitpid(pid , &wstatus , WNOHANG));
    else{
      try(waitpid(pid , &wstatus,WUNTRACED));

    }
    
    job->pipeline->head->pid = pid;
      
    statusExit = changeStatusExitParent(wstatus);
    if(!bg)
      restaurerAvantPlanEnfant(wstatus , getpgrp(),mode);
    
    break;
  }
  return statusExit;
}



void connexionPremierCommand(int fileCoteEcriture){
  try(dup2(fileCoteEcriture , STDOUT_FILENO));
  try(close(fileCoteEcriture));

}

void connexionDerniereCommand(int fileCoteLecture ){
  try(dup2(fileCoteLecture , STDIN_FILENO));
  try(close(fileCoteLecture));

}


void connexionMiddleCommand(int fileCoteLecturePrec , int fileCoteEcriture){

  try(dup2(fileCoteLecturePrec , STDIN_FILENO));  
  try(close(fileCoteLecturePrec));
  try(dup2(fileCoteEcriture , STDOUT_FILENO));
  try(close(fileCoteEcriture));
}


void changePidProcs(Proc * tmp  , Proc * head , pid_t pid){
  for (; head; head = head->next)
  {
    if(head == tmp)
      head->pid = pid;
  }
  
}

void dernierProcessus(JobList *joblist ,int pipefd_lecture , Proc * end , Proc * head, int statusExit , bool mode){
  pid_t pid;

  

  switch (pid = try(fork()))
  {
  case 0:
    connexionDerniereCommand(pipefd_lecture);
    redirectionInputOutput(end->redin , end->redout , end->append);
    creeGroupEnfant(0,getpgid(getppid()),mode);

    commandeIntegrer(joblist ,end->args->size , end->args->array ,statusExit);
    break;
  
  default:
    creeGroupParent(pid , getpgid(getppid()) ,mode);
    
    break;
  }
  changePidProcs(end  , head , pid);
}

int cleanProcessusPipelineBackground(int dernierCodeRetour , Proc * head){
    int statusExit = dernierCodeRetour;
    Proc * tmp = head;
    for (;head; )
    {
        if(!tmp)
          tmp = head;
        int wstatus;
        Proc * tmp = head;
        try(waitpid(tmp->pid,&wstatus , WNOHANG));
        tmp = tmp->next;

        if(WIFEXITED(wstatus)){
          head = head->next;
          statusExit = changeStatusExitParent(wstatus);
        }
          
        

    }
    return statusExit;
}

int cleanAllProcessusBackground(JobList * job ,int dernierCodeRetour){
  if(!job)
    return dernierCodeRetour;
  int statusExit = dernierCodeRetour;
  for (;job->head; job->head = job->head->next)
  {
    if(job->head)
      statusExit = cleanProcessusPipelineBackground(dernierCodeRetour , job->head->pipeline->head );
  }
  return statusExit;
}

int clearProcessusPipeline(bool bg,Proc * head , int dernierCodeRetour , bool mode){
  int statusExit = dernierCodeRetour;
  switch (bg)
  {
    case true:
      /* code */
     
      break;

    default:
      for (;head; )
      {
        int wstatus;
        try(waitpid(head->pid,&wstatus , WUNTRACED));
        head = head->next;
        statusExit = changeStatusExitParent(wstatus);
        restaurerAvantPlanEnfant(wstatus , getpgrp(),mode);

      }
      break;
  }
  return statusExit;
  
}



int exercice6(JobList *joblist,Job *job , int dernierCodeRetour , bool mode){
  Proc * head = job->pipeline->head;
  Proc * end = job->pipeline->tail;
  int fd_stdin = STDIN_FILENO , pipefd[2] , statusExit = dernierCodeRetour;
  Proc * tmp = job->pipeline->head;

  pid_t pid;
  if(head == end){
      return exercice5(joblist,job,job->pipeline->head->args->size ,job->pipeline->head->args->array, job->bg , job->pipeline->head->redin , job->pipeline->head->redout , job->pipeline->head->append , statusExit , mode);

  }
  for (;  tmp != end; tmp = tmp->next)
  {
   
    try(pipe(pipefd));
    switch (pid = try(fork()))
      {
      case 0:
        if(head == tmp)
          connexionPremierCommand(pipefd[1]);
        else
          connexionMiddleCommand(fd_stdin , pipefd[1]);
        creeGroupEnfant(0,getpgid(getppid()),mode);
        redirectionInputOutput(tmp->redin , tmp->redout , tmp->append);
       

        commandeIntegrer(joblist,tmp->args->size,tmp->args->array ,statusExit);
        break;
      
      default:
        creeGroupParent(pid , getpgid(getppid()) ,mode);
        
        fd_stdin = pipefd[0];

        try(close(pipefd[1]));
        break;
      }
      changePidProcs(tmp  , job->pipeline->head , pid);
  }

  dernierProcessus( joblist,pipefd[0] , end , job->pipeline->head, statusExit , mode );
  
  head = job->pipeline->head;
  statusExit = clearProcessusPipeline(job->bg,head , statusExit , mode);
  
  return statusExit;
}

void creeGroupeShell(){
  pid_t pid = getpid();
  pid_t pgid = getpgid(pid);
  pid_t sid = getsid(pid);
  if(pid != sid){
    try(setpgid(pid , pgid));
    try(tcsetpgrp(STDIN_FILENO , pgid));
  }
    
}


void ignorerSignaux(){
  
    sigset_t set;
  
    sigemptyset(&set);
    sigaddset(&set, SIGINT);
    sigaddset(&set, SIGQUIT);
    sigaddset(&set, SIGTSTP);
    sigaddset(&set, SIGTTIN);
    sigaddset(&set, SIGTTOU);
    try(sigprocmask(SIG_BLOCK, &set , NULL));
  
  
}

void restaurerSignaux(){
    sigset_t set;
  
    sigemptyset(&set);
    sigaddset(&set, SIGINT);
    sigaddset(&set, SIGQUIT);
    sigaddset(&set, SIGTSTP);
    sigaddset(&set, SIGTTIN);
    sigaddset(&set, SIGTTOU);
    try(sigprocmask(SIG_UNBLOCK, &set , NULL));

}

bool modeInteractifOuLot(){
  if(isatty(STDIN_FILENO)){
    ignorerSignaux();
    creeGroupeShell();
  }
  return isatty(STDIN_FILENO);
}


int main(void) {

  int statusExit = 0;
  JobList * jobCleaner = newJobList();
  bool mode = modeInteractifOuLot();
  while (true) {
    char *line = readCmdLine();
    if (!line) {
      break;
    }
    Job *job = newJobFromCmdLine(line);
    if (job) {
      statusExit = exercice6(jobCleaner,job , statusExit , mode);
      updateStateJoblistProcessus(jobCleaner,job);

      if(!strcmp(job->pipeline->head->args->array[0] , "exit"))
        exit(statusExit);
      
    }
  }
  statusExit = cleanAllProcessusBackground(jobCleaner ,statusExit);
  delJobList(jobCleaner);
  exit(statusExit);
}
