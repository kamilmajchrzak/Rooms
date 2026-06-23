//
// Created by Kamil Majchrzak on 04/07/2025.
//

#ifndef IOBSERVER_H
#define IOBSERVER_H
#include "ISubject.h"

class ISubject;

enum class EventType {ON_HOVER, OFF_HOVER, ON_CLICK, ON_COLOR, type };

class IObserver {
public:
    virtual ~IObserver() {}
    virtual void UpdateObserver(ISubject* subject, EventType type) = 0;
};

#endif //IOBSERVER_H
