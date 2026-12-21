#ifndef _SSDETACHMISC_H_
#define _SSDETACHMISC_H_

//
// partDetach.h -- the death chain's part-detach callees.
//
#include <sim.h>
#include <simBase.h>
#include <m_mat3.h>
#include <m_point.h>
class SSObjectEvent;
class TaskCommandEvent;
class Vehicle;


#define SSDM_DEBRIS_PARAM 1000.0f

// Clears the vehicle's attached object and asks the manager to destroy it.


// Detaches every part of the vehicle, then marks the shape dirty.


#endif
