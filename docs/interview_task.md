# A framework for background tasks

## Context

A robot controller runs jobs: programs that users define to make a robot do a piece of work, for example pick parts from a bin and place them on a conveyor. A job executor runs the active job on the main thread of the program. The main thread runs at 1 kHz.

Today, everything a job does happens on that main thread. We want to let users define their own background tasks: work that runs alongside the job instead of on the main thread. Some examples of what users might want:

- Compute the next motion plan while the robot executes the current one, and let the job use it when it is ready.
- Monitor a sensor value and give the job a statistic computed from it (for example a running average or a threshold flag).
- Record data that the job produces, such as part measurements, and write it to storage.

A background task must be able to exchange data with the running job in both directions: the job can give data to a task, and a task can give data to the job.

## Your task

Design and implement a framework that lets users define and run their own background tasks. The framework must be:

- Generic. Users define their own tasks and the data they exchange. The framework must not need to change when a user adds a new task.
- Safe. Background tasks must not corrupt data or make the system behave incorrectly.

You decide what the framework does beyond this, and how. State the assumptions you make.

## What to present

1. Your design. Explain the architecture, the public interface a user writes a task against, how the job and the tasks exchange data, and why you chose this design over the alternatives you considered. Include what you left out and what you would do next.
2. Your code, in modern C++ (C++17 or later), on Linux. Be ready to show it and run it during the presentation. It must include the framework and at least two example tasks: one that gives data to the job and one that receives data from it. A small program that simulates the job and its main thread is enough; you do not need ROS or robot hardware. You may use any library that you would be comfortable defending in production.
3. Evidence that it works. Show us how you know that your framework does what your design says.

Scope. A well-reasoned solution of limited scope is better than a broad, shallow one. If you run out of time, tell us what is missing and how you would complete it.
