import sys
import time
import docx
from docx import Document
from docx.shared import Inches, Pt, RGBColor
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.enum.table import WD_TABLE_ALIGNMENT
from docx.oxml import OxmlElement, parse_xml
from docx.oxml.ns import nsdecls, qn

def set_cell_margins(cell, top=100, bottom=100, left=150, right=150):
    tcPr = cell._tc.get_or_add_tcPr()
    tcMar = OxmlElement('w:tcMar')
    for m, val in [('top', top), ('bottom', bottom), ('left', left), ('right', right)]:
        node = OxmlElement(f'w:{m}')
        node.set(qn('w:w'), str(val))
        node.set(qn('w:type'), 'dxa')
        tcMar.append(node)
    tcPr.append(tcMar)

def set_cell_background(cell, fill_hex):
    shading_elm = parse_xml(f'<w:shd {nsdecls("w")} w:fill="{fill_hex}"/>')
    cell._tc.get_or_add_tcPr().append(shading_elm)

def set_cell_border(cell, **kwargs):
    """
    Set cell borders
    kwargs can be: top, bottom, left, right
    value is a dictionary: {'sz': 12, 'val': 'single', 'color': 'FF0000', 'space': '0'}
    """
    tcPr = cell._tc.get_or_add_tcPr()
    tcBorders = tcPr.first_child_found_in("w:tcBorders")
    if tcBorders is None:
        tcBorders = OxmlElement('w:tcBorders')
        tcPr.append(tcBorders)
    
    for edge in ('top', 'left', 'bottom', 'right', 'insideH', 'insideV'):
        edge_data = kwargs.get(edge)
        if edge_data:
            border = OxmlElement(f'w:{edge}')
            for key, val in edge_data.items():
                border.set(qn(f'w:{key}'), str(val))
            tcBorders.append(border)

def add_heading_styled(doc, text):
    p = doc.add_paragraph()
    p.paragraph_format.space_before = Pt(12)
    p.paragraph_format.space_after = Pt(6)
    p.paragraph_format.keep_with_next = True
    
    run = p.add_run(text)
    run.font.name = 'Times New Roman'
    run.font.size = Pt(12)
    run.bold = True
    run.font.color.rgb = RGBColor(0, 0, 0)
    return p

def add_body_paragraph(doc, text, bold_prefix="", italic=False):
    p = doc.add_paragraph()
    p.paragraph_format.line_spacing = 1.15
    p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.JUSTIFY
    p.paragraph_format.space_after = Pt(6)
    
    if bold_prefix:
        r_pre = p.add_run(bold_prefix)
        r_pre.font.name = 'Times New Roman'
        r_pre.font.size = Pt(11)
        r_pre.bold = True
        
    run = p.add_run(text)
    run.font.name = 'Times New Roman'
    run.font.size = Pt(11)
    run.italic = italic
    return p

def main():
    doc = Document()
    
    # Configure 1 inch margins
    for s in doc.sections:
        s.top_margin = Inches(1)
        s.bottom_margin = Inches(1)
        s.left_margin = Inches(1)
        s.right_margin = Inches(1)
        
    # ==================== HEADER SECTION ====================
    # Centered Header text
    p_hdr = doc.add_paragraph()
    p_hdr.alignment = WD_ALIGN_PARAGRAPH.CENTER
    r_hdr = p_hdr.add_run(
        "RV College of Engineering\n"
        "Department of Computer Science & Engineering\n"
        "Principles of Programming in C | Course code - CS222IA"
    )
    r_hdr.font.name = 'Times New Roman'
    r_hdr.font.size = Pt(12)
    r_hdr.bold = True
    
    # Project Title and Details Table Box
    table_det = doc.add_table(rows=2, cols=3)
    table_det.alignment = WD_TABLE_ALIGNMENT.CENTER
    
    # Configure borders and margins for details box
    border_format = {'sz': 4, 'val': 'single', 'color': '000000', 'space': '0'}
    
    # Merge row 0 column 0, 1, 2 for Title
    cell_title = table_det.cell(0, 0)
    cell_title.merge(table_det.cell(0, 2))
    cell_title.text = "Title: Ultimate Expiry Date Tracker and Inventory Management System"
    set_cell_margins(cell_title, top=120, bottom=120, left=150, right=150)
    set_cell_border(cell_title, top=border_format, bottom=border_format, left=border_format, right=border_format)
    for p in cell_title.paragraphs:
        for r in p.runs:
            r.font.name = 'Times New Roman'
            r.font.size = Pt(11)
            r.bold = True
            
    # Row 1 Details
    cell_team = table_det.cell(1, 0)
    cell_team.text = "Team - 23"
    set_cell_margins(cell_team, top=120, bottom=120, left=150, right=150)
    set_cell_border(cell_team, top=border_format, bottom=border_format, left=border_format, right=border_format)
    for p in cell_team.paragraphs:
        for r in p.runs:
            r.font.name = 'Times New Roman'
            r.font.size = Pt(11)
            r.bold = True
            
    cell_usn = table_det.cell(1, 1)
    cell_usn.text = "USN\n1RV25CI091\n1RV25CI128\n1RV25CI110"
    set_cell_margins(cell_usn, top=120, bottom=120, left=150, right=150)
    set_cell_border(cell_usn, top=border_format, bottom=border_format, left=border_format, right=border_format)
    for p in cell_usn.paragraphs:
        for r in p.runs:
            r.font.name = 'Times New Roman'
            r.font.size = Pt(11)
            
    cell_name = table_det.cell(1, 2)
    cell_name.text = "NAME\nMahanth P\nPrajwal\nNeel Kamal"
    set_cell_margins(cell_name, top=120, bottom=120, left=150, right=150)
    set_cell_border(cell_name, top=border_format, bottom=border_format, left=border_format, right=border_format)
    for p in cell_name.paragraphs:
        for r in p.runs:
            r.font.name = 'Times New Roman'
            r.font.size = Pt(11)
            
    # Draw horizontal line separating header from abstract
    p_sep = doc.add_paragraph()
    p_sep.paragraph_format.space_before = Pt(10)
    r_sep = p_sep.add_run("_________________________________________________________________________________")
    r_sep.font.color.rgb = RGBColor(128, 128, 128)
    
    # ==================== ABSTRACT ====================
    add_heading_styled(doc, "ABSTRACT")
    add_body_paragraph(
        doc,
        "In household and commercial environments, effective inventory control and food waste management are critical, "
        "particularly when tracking items with dynamic expiration dates. The Ultimate Expiry Date Tracker and Inventory "
        "Management System project presents a Smart Inventory Tracker designed to automate expiration monitoring, "
        "consumption speed logging, and category budget controls. By utilizing a robust C programming backend, the "
        "system processes stock records—including ID, categories, dates, quantity, and unit prices—through an "
        "automated warning scoring calculation to determine critical warning levels (Safe, Warning, Critical, Expired). "
        "To enhance user interaction and eliminate typing errors, the project integrates a dynamic, CustomTkinter "
        "desktop dashboard that visualizes real-time status pill filters and incorporates smooth range sliders. "
        "This architecture decouples heavy database serialization (XOR obfuscation) from modern visualization, "
        "ensuring efficient data processing and intuitive reporting. This project demonstrates the practical application "
        "of C programming, data structures, and file I/O to solve real-world problems in household logistics and "
        "financial cost-impact assessment."
    )
    
    # ==================== OBJECTIVES ====================
    add_heading_styled(doc, "OBJECTIVES")
    add_body_paragraph(
        doc,
        "To develop a C-based backend that evaluates product warning status using date calculations and shelf-life arithmetic.",
        bold_prefix="•  Automated Expiry Assessment: "
    )
    add_body_paragraph(
        doc,
        "To implement persistent data storage using shared CSV files (inventory.csv, budgets.csv, audit.log) with symmetric XOR encryption.",
        bold_prefix="•  Efficient Data Encryption: "
    )
    add_body_paragraph(
        doc,
        "To provide a user-friendly, real-time CustomTkinter desktop interface featuring interactive quick-filter status pill badges and faders.",
        bold_prefix="•  Enhanced Visual Control: "
    )
    
    # ==================== PROPOSED SYSTEM ====================
    add_heading_styled(doc, "PROPOSED SYSTEM")
    add_body_paragraph(doc, "The system utilizes a dual-layer, synchronized architecture:")
    add_body_paragraph(
        doc,
        "Handles the core logic, memory management (resizing arrays), date evaluations, and file serialization. It includes backup generation, CSV report exporting, and the primary XOR (0x5A key) file encryption/decryption routines.",
        bold_prefix="•  Backend (C): "
    )
    add_body_paragraph(
        doc,
        "Acts as the modern face of the system. It reads and writes to the exact same CSV files. It offers graphical cards, budget progress meters, click-to-filter status badges, and fader sliders for entering shelf-lives, quantities, and prices without typing.",
        bold_prefix="•  Frontend (CustomTkinter GUI): "
    )
    
    # ==================== TECHNOLOGIES USED ====================
    add_heading_styled(doc, "TECHNOLOGIES USED")
    
    table_tech = doc.add_table(rows=5, cols=2)
    table_tech.alignment = WD_TABLE_ALIGNMENT.CENTER
    
    tech_headers = ["Component", "Technology"]
    hdr_tech_cells = table_tech.rows[0].cells
    for i, title in enumerate(tech_headers):
        hdr_tech_cells[i].text = title
        set_cell_background(hdr_tech_cells[i], "D1D1D6")
        set_cell_margins(hdr_tech_cells[i])
        for p in hdr_tech_cells[i].paragraphs:
            p.alignment = WD_ALIGN_PARAGRAPH.CENTER
            for r in p.runs:
                r.bold = True
                r.font.name = 'Times New Roman'
                r.font.size = Pt(10)
                
    tech_data = [
        ("Backend", "C Programming Language (C99)"),
        ("Frontend", "CustomTkinter (Python 3.13)"),
        ("Data Persistence", "CSV Flat Files (.csv)"),
        ("Data Interoperability", "XOR File Encryption Sync")
    ]
    
    for idx, (comp, tech) in enumerate(tech_data):
        row = table_tech.rows[idx+1]
        row.cells[0].text = comp
        row.cells[1].text = tech
        
        for cell in row.cells:
            set_cell_margins(cell)
            set_cell_border(cell, top={'sz': 2, 'val': 'single', 'color': 'D1D1D6'}, bottom={'sz': 2, 'val': 'single', 'color': 'D1D1D6'})
            for p in cell.paragraphs:
                p.alignment = WD_ALIGN_PARAGRAPH.JUSTIFY
                for r in p.runs:
                    r.font.name = 'Times New Roman'
                    r.font.size = Pt(10)
                    
    p_space2 = doc.add_paragraph()
    p_space2.paragraph_format.space_before = Pt(5)

    # ==================== EXPECTED OUTPUT ====================
    add_heading_styled(doc, "EXPECTED OUTPUT")
    add_body_paragraph(doc, "A functional terminal-based menu compiled via TCC C compiler for raw record operations.", bold_prefix="•  ")
    add_body_paragraph(doc, "Automated alert categorizations (Safe, Warning, Critical, Expired) for each consumable.", bold_prefix="•  ")
    add_body_paragraph(doc, "A live, modern CustomTkinter desktop interface displaying active inventory metrics, category expense limits, and cost analysis charts in Indian Rupees (₹).", bold_prefix="•  ")
    
    # ==================== APPLICATIONS ====================
    add_heading_styled(doc, "APPLICATIONS")
    add_body_paragraph(
        doc,
        "Minimizes household food waste by highlighting items nearing expiry and tracking monthly grocery costs against limits.",
        bold_prefix="•  Household Logistics: "
    )
    add_body_paragraph(
        doc,
        "Assists clinics and domestic medicine cabinets in monitoring drug expiration dates and tracking financial medicine losses.",
        bold_prefix="•  Pharmacy Stock Control: "
    )
    add_body_paragraph(
        doc,
        "Provides a visual record of retail goods sorted by shelf lives for small business setups.",
        bold_prefix="•  Retail Goods Inventory: "
    )
    
    # ==================== FUTURE ENHANCEMENTS ====================
    add_heading_styled(doc, "FUTURE ENHANCEMENTS")
    add_body_paragraph(
        doc,
        "Interfacing with physical USB barcode scanners and online UPC databases to auto-populate item fields on scan.",
        bold_prefix="•  Barcode & API Integration: "
    )
    add_body_paragraph(
        doc,
        "Recommending food recipes based on grocery items that are entering the warning/critical expiry zone.",
        bold_prefix="•  Recipe Recommendation Engine: "
    )
    add_body_paragraph(
        doc,
        "Moving database persistence from local CSVs to a cloud-synced Firebase/PostgreSQL system for multi-device login.",
        bold_prefix="•  Cloud Database Synchronization: "
    )
    
    # ==================== SIGNATURE BLOCK ====================
    p_sig = doc.add_paragraph()
    p_sig.paragraph_format.space_before = Pt(40)
    p_sig.paragraph_format.keep_with_next = True
    r_sig = p_sig.add_run(
        "Signature of Guide\n"
        "Asst. Prof. Rushikesh Anil Padaki\n"
        "Assistant Professor, Dept. CSE, RVCE"
    )
    r_sig.font.name = 'Times New Roman'
    r_sig.font.size = Pt(11)
    r_sig.bold = True
    
    # Save synopsis with retry loop
    syn_dest = r"C:\Users\mahan\OneDrive\Desktop\Project_Synopsis.docx"
    for attempt in range(1, 11):
        try:
            doc.save(syn_dest)
            print("Synopsis generated successfully on Desktop!")
            break
        except PermissionError:
            print(f"[Attempt {attempt}/10] Permission denied. Please close 'Project_Synopsis.docx' in Microsoft Word so it can be updated.")
            if attempt == 10:
                print("Failed to save after 10 attempts. Please close Word and run the script again.")
                sys.exit(1)
            time.sleep(3)

if __name__ == "__main__":
    main()
