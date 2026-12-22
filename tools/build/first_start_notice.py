# SPDX-License-Identifier: GPL-3.0-only
# adds the popup of platform/idrive/notice.hpp to a page's iDrive description
import xml.etree.ElementTree as ET

LINES = (6, 7, 8)
TITLE, STATE, EVENT, DISMISS, BUTTON_TEXT, BUTTON, LABELS = 9, 11, 12, 13, 14, 15, 16


# the description with the popup as bytes
def with_notice(root):
    add_notice(root)
    xml = ET.tostring(root, encoding="unicode").replace(" />", "/>")
    # iDrive drops the last state of a description that does not end with a newline
    return ('<?xml version="1.0" encoding="UTF-8"?>\n' + xml.rstrip() + "\n").encode()


def add_notice(root):
    app = root.find("pluginApp")
    used = {node.get("id") for node in app.iter() if node.tag != "property"}
    ids = [*LINES, TITLE, STATE, EVENT, DISMISS, BUTTON_TEXT, BUTTON, *range(LABELS, LABELS + len(LINES))]
    taken = used & {str(i) for i in ids}
    if taken:
        raise ValueError(f"ids of the first start notice are taken: {sorted(taken)}")
    models = app.find("models")
    for model in (*LINES, TITLE, BUTTON_TEXT):
        ET.SubElement(models, "raDataModel", id=str(model))
    ET.SubElement(app.find("actions"), "raAction", id=str(DISMISS))
    ET.SubElement(app.find("events"), "popupEvent", id=str(EVENT), priority="3", target=str(STATE))
    popup = ET.SubElement(app.find("hmiStates"), "popupHmiState", id=str(STATE), textModel=str(TITLE))
    components = ET.SubElement(popup, "components")
    for label, model in enumerate(LINES, LABELS):
        line = ET.SubElement(components, "label", id=str(label), model=str(model))
        ET.SubElement(ET.SubElement(line, "properties"), "property", id="2", value="false")
    ET.SubElement(components, "button", id=str(BUTTON), action=str(DISMISS), model=str(BUTTON_TEXT))
