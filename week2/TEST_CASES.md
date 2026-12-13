# Week 2 Test Cases

Run these tests in Wokwi after importing the project. Mark Pass only after observing the expected result yourself.

| ID | Test | Expected result | Status |
|---|---|---|---|
| T01 | ESP32 startup | System startup banner appears | Not tested in this checklist |
| T02 | MPU6050 detection | `MPU6050 INITIALIZED!` appears | Not tested in this checklist |
| T03 | FreeRTOS objects | Both queues and serial mutex created | Not tested in this checklist |
| T04 | Task creation | Three tasks created successfully | Not tested in this checklist |
| T05 | Sensor sampling | Sample count increases over time | Not tested in this checklist |
| T06 | First button press | LED toggles ON | Not tested in this checklist |
| T07 | Second button press | LED toggles OFF | Not tested in this checklist |
| T08 | Repeated presses | LED alternates ON/OFF | Not tested in this checklist |
| T09 | Debounce | Rapid edges within 200 ms are filtered | Not tested in this checklist |
| T10 | Sensor + button concurrency | Sensor reports continue while button is used | Not tested in this checklist |
| T11 | Serial mutex | Output lines remain readable | Not tested in this checklist |
| T12 | Idle button | No event while button is untouched | Not tested in this checklist |
| T13 | Restart | System initializes and resumes after restart | Not tested in this checklist |

The user's earlier supplied log already showed successful MPU6050 initialization, queue/mutex creation, task creation, continuous sensor reports, and button toggling ON then OFF. Tests T08–T13 should still be deliberately run and documented if required by the course.
