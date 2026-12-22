# SPDX-License-Identifier: GPL-3.0-only
# positions that iDrive itself switches when its split screen goes on or off
import xml.etree.ElementTree as ET

WIDTH = 690  # what is left of a page's 1024 pixels
HIDDEN = 2000  # right of the screen: iDrive ignores such a condition on a component's visibility


def position(properties, key, full, split):
    node = ET.SubElement(properties, "property", id=str(key), value=str(full))
    if full == split:
        return
    condition = ET.SubElement(node, "condition", conditionType="LAYOUTBAG")
    assignments = ET.SubElement(condition, "assignments")
    for layout, value in enumerate((full, split, full)):
        ET.SubElement(assignments, "assignment", conditionValue=str(layout), value=str(value))
