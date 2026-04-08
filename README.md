# Stata concurrent synchronization plugin

Stata has no inherent synchronization mechanisms that can be used to serialize sections of script between multiple concurrent instances.  For example, if five scripts are all running at the same time and all wish to modify a single file, those five scripts must cooperate to ensure only one of them is making changes at any one time.

This Stata plugin uses file advisory locks to accomplish that synchronization.  Upon reaching a critical section of code (where the scripts are making changes to the shared resource) a lock must be acquired:

```
. program mutex, plugin

. plugin call mutex, lock "../County_HS_SummaryReportP4.xlsx.lock"
Acquiring lock on '../County_HS_SummaryReportP4.xlsx.lock'...
Lock acquired on '../County_HS_SummaryReportP4.xlsx.lock' after 88 second(s)
. 
. putexcel set "../County_HS_SummaryReportP4.xlsx", sheet(QN97,replace) modify
   :
```

In this example, another one of the concurrent Stata scripts was writing to `../County_HS_SummaryReportP4.xlsx` when this script attempted to acquire the lock; thus, this copy waited for 88 seconds until the other finished writing to the file and released its lock.  The lock is released using the `unlock` command to the plugin:

```
. plugin call mutex, unlock
Mutex unlock of '../County_HS_SummaryReportP4.xlsx.lock' successful
```

## Building the plugin

A `Makefile` is present which uses the native `gcc` to compile and link the plugin.  The `stplugin.h` and `stplugin.c` files are provided by Stata for plugin development.  See:

    https://www.stata.com/plugins/

for more information on Stata plugins.

The `mutex.plugin` produced by `make` should be copied to the working directory in which Stata is run.  Alternatively, a full path to the plugin can be specified when it is loaded:

```
. program mutex, plugin using("/home/1001/.stata/plugins/mutex.plugin")
```

This assumes I created `/home/1001/.stata/plugins` and copied the `mutex.plugin` shared object to that directory.
