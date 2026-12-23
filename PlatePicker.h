#pragma once
class QWidget;
struct Project;

/** Show the occupied plates. Return the actual plate ID, or zero on cancel. */
int choosePlate(QWidget *aParent, const Project &aProject);
