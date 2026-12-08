// Консоль и разовое измерение.
#pragma once

#include <QTextStream>
#include "serial_link.h"

int runConsole(SerialLink &link, QTextStream &out);
int measureOnceExitCode(SerialLink &link, QTextStream &diag, QTextStream &result);
