# xv6-riscv Scheduler Implementation Report

## Overview
This report documents the implementation of custom schedulers for xv6-riscv, including a First-Come-First-Served (FCFS) scheduler and a Completely Fair Scheduler (CFS) with priority support. The implementation extends the basic round-robin scheduler with advanced scheduling algorithms.

## Part A: System Call Implementation

### getreadcount() System Call
**Purpose**: Track and return the total number of bytes read from files across the entire system.

**Implementation Details**:
- **Location**: `kernel/sysfile.c` (sys_read function modification)
- **Global Variable**: `total_bytes_read` declared in `kernel/defs.h`
- **System Call Number**: 22 (SYS_getreadcount)
- **Functionality**: Increments `total_bytes_read` every time `sys_read()` is called

**Code Changes**:
```c
// In kernel/sysfile.c - sys_read function
total_bytes_read += r;  // Track total bytes read system-wide

// In kernel/sysproc.c
uint64 sys_getreadcount(void) {
  return total_bytes_read;
}
```

**Testing**: 
- Test program: `user/readcount.c`
- Validates byte counting across multiple file reads
- Demonstrates cumulative tracking functionality

## Part B: Scheduler Implementations

### Build System Integration
**Makefile Configuration**:
- Conditional compilation using preprocessor directives
- Single CPU enforcement for all custom schedulers: `CPUS := 1`
- Scheduler selection: `make SCHEDULER=FCFS` or `make SCHEDULER=CFS`

```makefile
# Scheduler support
ifdef SCHEDULER
CFLAGS += -D$(SCHEDULER)
# Force single CPU for all custom schedulers to ensure proper behavior
CPUS := 1
endif
```

### Phase 1: First-Come-First-Served (FCFS) Scheduler

**Algorithm**: Non-preemptive scheduling based on process creation time.

**Key Features**:
1. **Process Selection**: Always selects the process with the earliest `creation_time`
2. **Non-preemptive**: Once a process starts running, it runs to completion
3. **Creation Time Tracking**: Uses `ticks` and a counter for unique timestamps

**Implementation**:
```c
#ifdef FCFS
// FCFS Scheduler: Find the runnable process with earliest creation time
struct proc *earliest = 0;
for(p = proc; p < &proc[NPROC]; p++) {
  acquire(&p->lock);
  if(p->state == RUNNABLE) {
    if(earliest == 0 || p->creation_time < earliest->creation_time) {
      if(earliest != 0) {
        release(&earliest->lock);
      }
      earliest = p;
    } else {
      release(&p->lock);
    }
  } else {
    release(&p->lock);
  }
}
#endif
```

**Process Structure Extension**:
```c
struct proc {
  // ... existing fields ...
  uint64 creation_time;    // When process was created
};
```

**Debugging Features**:
- **Ctrl+P Display**: Shows process creation times and scheduling order
- **FCFS Scheduling Order**: Displays processes sorted by creation time
- **Next Process Indicator**: Shows which process will run next

### Phase 2: Completely Fair Scheduler (CFS)

**Algorithm**: Priority-based fair scheduling using virtual runtime and nice values.

**Core Concepts**:
1. **Virtual Runtime (vruntime)**: Normalized runtime based on process priority
2. **Nice Values**: Priority levels from -20 (highest) to +19 (lowest)
3. **Weight Calculation**: Exponential weight based on nice values
4. **Fair Scheduling**: Always picks process with lowest vruntime

**Key Components**:

#### 1. Weight Calculation System
```c
// Pre-calculated weight table for efficiency
static uint64 nice_to_weight[40] = {
  /* nice -20 */ 88761,  // Highest priority = largest weight
  /* nice   0 */ 1024,   // Default weight
  /* nice  19 */ 15      // Lowest priority = smallest weight
};

uint64 calculate_weight(int nice) {
  int index = nice + 20; // Convert nice (-20 to +19) to index (0 to 39)
  return nice_to_weight[index];
}
```

#### 2. Process Structure for CFS
```c
struct proc {
  // ... existing fields ...
  int nice;                    // Priority: -20 (high) to +19 (low)
  uint64 vruntime;            // Virtual runtime (key for scheduling)
  uint64 weight;              // Process weight (calculated from nice)
  uint64 creation_time;       // When process was created
};
```

#### 3. CFS Scheduler Algorithm
```c
#ifdef CFS
// Two-pass algorithm for efficiency
struct proc *selected = 0;
uint64 min_vruntime = ~0ULL;
int runnable_count = 0;

// FIRST PASS: Count runnable processes and find min vruntime
for(p = proc; p < &proc[NPROC]; p++) {
  acquire(&p->lock);
  if(p->state == RUNNABLE) {
    runnable_count++;
    if(p->vruntime < min_vruntime) {
      min_vruntime = p->vruntime;
    }
  }
  release(&p->lock);
}

// SECOND PASS: Find the process with min vruntime
for(p = proc; p < &proc[NPROC]; p++) {
  acquire(&p->lock);
  if(p->state == RUNNABLE && p->vruntime == min_vruntime) {
    selected = p;
    break;
  }
  release(&p->lock);
}
#endif
```

#### 4. Time Slice and vruntime Updates
```c
// Dynamic time slice calculation
int time_slice = TARGET_LATENCY / runnable_count;
if(time_slice < MIN_TIMESLICE) time_slice = MIN_TIMESLICE;

// vruntime update after process execution
uint64 vruntime_increase = (time_slice * NICE_0_WEIGHT) / selected->weight;
selected->vruntime += vruntime_increase;
```

**CFS Constants**:
- `TARGET_LATENCY`: 48 ticks (target scheduling period)
- `MIN_TIMESLICE`: 3 ticks (minimum time slice)
- `NICE_0_WEIGHT`: 1024 (default weight for nice value 0)

#### 5. setnice() System Call
**Purpose**: Allow processes to change their priority during execution.

```c
uint64 sys_setnice(void) {
  int nice_value;
  argint(0, &nice_value);
  
  // Validate nice value range (-20 to +19)
  if(nice_value < -20 || nice_value > 19) {
    return -1;
  }
  
  struct proc *p = myproc();
  acquire(&p->lock);
  
  p->nice = nice_value;
  p->weight = calculate_weight(nice_value);
  
  release(&p->lock);
  return 0;
}
```

### Debugging and Monitoring

#### Enhanced procdump() Function
**Ctrl+P Display Features**:

**For CFS**:
```
=== CFS Scheduler Info (Ctrl+P) ===
PID    State   Name        Nice    vRuntime    Weight    Slice
----   -----   ----        ----    --------    -----     -----
```

**For FCFS**:
```
=== FCFS Scheduler Info (Ctrl+P) ===
PID    State   Name        Creation Time    Process Order
----   -----   ----        -------------    -------------
```

#### CFS Debug Output
The scheduler provides real-time debugging information:
```
CFS: Running PID 4 (nice=-5, vruntime=120, weight=3121) for 12 ticks
CFS: PID 4 finished, new vruntime=135
CFS: Available processes after PID 4:
  PID 5: vruntime=140, nice=0, weight=1024
  PID 6: vruntime=180, nice=5, weight=335
CFS: Next selection will pick process with lowest vruntime
```

## Test Programs

### 1. FCFS Test (`user/fcfstest.c`)
- Creates 4 processes with 10-second CPU-intensive tasks
- Validates First-Come-First-Served ordering
- Measures completion times and order

### 2. CFS Test (`user/cfstest.c`)
- Creates 5 processes with different nice values: {0, -5, 5, -10, 10}
- Uses 2-second CPU tasks for quick testing
- Calls `setnice()` to set different priorities
- Demonstrates priority-based CPU allocation

## Technical Implementation Details

### Concurrency and Locking
- **Single CPU Operation**: All custom schedulers run on single CPU to ensure deterministic behavior
- **Process Lock Management**: Careful lock acquisition/release to prevent deadlocks
- **Atomic Operations**: Critical sections protected with spinlocks

### Memory Management
- **Process Structure**: Extended `struct proc` with scheduler-specific fields
- **Conditional Compilation**: Fields only included when relevant scheduler is active
- **Weight Table**: Pre-calculated for performance efficiency

### Performance Optimizations
- **Two-Pass Algorithm**: Efficient O(n) CFS process selection
- **Lookup Tables**: Pre-calculated nice-to-weight mappings
- **Minimal Locking**: Reduced lock contention through careful design

## Key Algorithmic Insights

### CFS Fairness Formula
The core CFS fairness is achieved through the vruntime calculation:

```
vruntime_increase = (actual_time_slice * 1024) / process_weight
```

**Impact**:
- High priority processes (large weight): vruntime increases slowly → scheduled more often
- Low priority processes (small weight): vruntime increases quickly → scheduled less often
- Equal priority processes: vruntime increases at same rate → fair round-robin

### FCFS Determinism
FCFS ensures strict process ordering through:
- Unique creation timestamps using `ticks * 1000 + counter`
- Non-preemptive execution (process runs until completion)
- Single CPU operation (no parallel execution)

## Testing and Validation

### Expected Behaviors

**FCFS**:
- Processes execute in strict creation order
- Only one process in "run" state at any time
- No preemption - processes run to completion

**CFS**:
- Processes with lower nice values get more CPU time
- vruntime progression reflects priority differences
- Fair allocation proportional to weights
- Process selection always picks lowest vruntime

### Debugging Tools
1. **Ctrl+P**: Real-time scheduler state display
2. **Process dumps**: Complete process information
3. **Scheduling order**: Next process predictions
4. **Runtime tracking**: vruntime and weight monitoring

## Conclusion

This implementation successfully demonstrates:
1. **Advanced Scheduling**: Two different scheduling algorithms beyond round-robin
2. **System Call Development**: Complete system call implementation cycle
3. **Priority Systems**: Nice value-based priority scheduling
4. **Real-time Debugging**: Comprehensive monitoring and debugging tools
5. **Performance Engineering**: Efficient algorithms with proper locking

The schedulers provide a solid foundation for understanding operating system scheduling theory and implementation in a real kernel environment.
