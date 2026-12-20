const VIEW_META = {
  search: {
    title: "Formula Search",
    subtitle: "Search exam formulas by keyword, subject, and unit."
  },
  subjects: {
    title: "All Subjects",
    subtitle: "Browse your four syllabus subjects and jump directly to formulas or revision notes."
  },
  notes: {
    title: "Revision Notes",
    subtitle: "Quick definitions and unit summaries for fast exam review."
  },
  revision: {
    title: "Last Minute Revision",
    subtitle: "Your bookmarked formulas and notes saved in one place for quick review before exams."
  },
  add: {
    title: "Add New Content",
    subtitle: "Save a new formula, definition, or summary directly to your repository."
  }
};

const BOOKMARKS_KEY = "examhelper-bookmarks";

const SUBJECT_ICONS = {
  "Basic Electrical Engineering": "Ω",
  "C Programming": "C",
  "Physics": "Φ",
  "Engineering Mathematics - 1": "∫"
};

const state = {
  subjects: [],
  allFormulas: [],
  allNotes: [],
  formulaSubject: "All",
  noteSubject: "All",
  bookmarks: loadBookmarks(),
  toastTimer: null
};

function loadBookmarks() {
  try {
    const raw = localStorage.getItem(BOOKMARKS_KEY);
    if (!raw) return { formulas: [], notes: [] };
    const parsed = JSON.parse(raw);
    return {
      formulas: Array.isArray(parsed.formulas) ? parsed.formulas.map(Number) : [],
      notes: Array.isArray(parsed.notes) ? parsed.notes.map(Number) : []
    };
  } catch {
    return { formulas: [], notes: [] };
  }
}

function saveBookmarks() {
  localStorage.setItem(BOOKMARKS_KEY, JSON.stringify(state.bookmarks));
  updateRevisionBadge();
}

function isBookmarked(type, id) {
  return state.bookmarks[type].includes(Number(id));
}

function toggleBookmark(type, id) {
  const numId = Number(id);
  const list = state.bookmarks[type];
  const idx = list.indexOf(numId);
  if (idx >= 0) {
    list.splice(idx, 1);
    showToast("Removed from Last Minute Revision.", "success");
  } else {
    list.push(numId);
    showToast("Bookmarked for Last Minute Revision!", "success");
  }
  saveBookmarks();
  refreshBookmarkButtons();
  renderRevisionView();
}

function updateRevisionBadge() {
  const total = state.bookmarks.formulas.length + state.bookmarks.notes.length;
  const badge = $("revision-badge");
  if (badge) {
    badge.textContent = total;
    badge.classList.toggle("hidden", total === 0);
  }
}

function refreshBookmarkButtons() {
  document.querySelectorAll("[data-bookmark-type]").forEach((btn) => {
    const type = btn.dataset.bookmarkType;
    const id = Number(btn.dataset.bookmarkId);
    const saved = isBookmarked(type, id);
    btn.classList.toggle("active", saved);
    btn.setAttribute("aria-pressed", saved ? "true" : "false");
    btn.textContent = saved ? "★ Saved" : "☆ Bookmark";
  });
}

const $ = (id) => document.getElementById(id);

function escapeHtml(str) {
  return String(str)
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;")
    .replace(/'/g, "&#39;");
}

function showToast(message, type = "success") {
  const toast = $("toast");
  toast.textContent = message;
  toast.className = `toast ${type}`;
  clearTimeout(state.toastTimer);
  state.toastTimer = setTimeout(() => {
    toast.classList.add("hidden");
  }, 3000);
}

function switchView(viewName) {
  document.querySelectorAll(".nav-item").forEach((btn) => {
    btn.classList.toggle("active", btn.dataset.view === viewName);
  });
  document.querySelectorAll(".view").forEach((sec) => {
    sec.classList.toggle("active", sec.id === `view-${viewName}`);
  });
  const meta = VIEW_META[viewName];
  if (meta) {
    $("view-title").textContent = meta.title;
    $("view-subtitle").textContent = meta.subtitle;
  }
}

function renderSubjectChips(containerId, activeSubject, onSelect) {
  const container = $(containerId);
  const allNames = ["All", ...state.subjects.map((s) => s.name)];
  container.innerHTML = allNames
    .map(
      (name) =>
        `<button type="button" class="chip ${name === activeSubject ? "active" : ""}" data-subject="${escapeHtml(name)}">${
          name === "All" ? "All Subjects" : escapeHtml(name)
        }</button>`
    )
    .join("");

  container.querySelectorAll(".chip").forEach((chip) => {
    chip.addEventListener("click", () => onSelect(chip.dataset.subject));
  });
}

function renderSubjectsGrid() {
  const grid = $("subjects-grid");
  grid.innerHTML = state.subjects
    .map((s) => {
      const icon = SUBJECT_ICONS[s.name] || "S";
      return `
        <div class="subject-card">
          <div class="subject-icon">${escapeHtml(icon)}</div>
          <h3>${escapeHtml(s.name)}</h3>
          <div class="subject-stats">
            <span><strong>${s.formulas}</strong> Formulas</span>
            <span><strong>${s.notes}</strong> Notes</span>
          </div>
          <div class="subject-actions">
            <button type="button" class="btn btn-primary" data-open-formulas="${escapeHtml(s.name)}">Formulas</button>
            <button type="button" class="btn btn-ghost" data-open-notes="${escapeHtml(s.name)}">Notes</button>
          </div>
        </div>
      `;
    })
    .join("");

  grid.querySelectorAll("[data-open-formulas]").forEach((btn) => {
    btn.addEventListener("click", () => {
      state.formulaSubject = btn.dataset.openFormulas;
      $("formula-unit-select").value = "0";
      renderSubjectChips("formula-subject-chips", state.formulaSubject, selectFormulaSubject);
      switchView("search");
      loadFormulas();
    });
  });

  grid.querySelectorAll("[data-open-notes]").forEach((btn) => {
    btn.addEventListener("click", () => {
      state.noteSubject = btn.dataset.openNotes;
      $("note-unit-select").value = "0";
      renderSubjectChips("note-subject-chips", state.noteSubject, selectNoteSubject);
      switchView("notes");
      loadNotes();
    });
  });
}

function populateSubjectSelect() {
  const select = $("entry-subject");
  select.innerHTML = state.subjects
    .map((s) => `<option value="${escapeHtml(s.name)}">${escapeHtml(s.name)}</option>`)
    .join("");
}

function buildFormulaCard(f) {
  const saved = isBookmarked("formulas", f.id);
  return `
    <article class="card">
      <div class="card-meta">
        <div class="card-meta-left">
          <span class="badge badge-subject">${escapeHtml(f.subject)}</span>
          <span class="badge badge-unit">Unit ${f.unit}</span>
        </div>
        <button
          type="button"
          class="bookmark-btn ${saved ? "active" : ""}"
          data-bookmark-type="formulas"
          data-bookmark-id="${f.id}"
          aria-pressed="${saved ? "true" : "false"}"
        >${saved ? "★ Saved" : "☆ Bookmark"}</button>
      </div>
      <h3>${escapeHtml(f.topic)}</h3>
      <div class="expression-box">
        <code>${escapeHtml(f.expression)}</code>
        <button type="button" class="copy-btn" data-copy="${escapeHtml(f.expression)}">Copy</button>
      </div>
      <p class="card-desc">${escapeHtml(f.explanation)}</p>
    </article>
  `;
}

function buildNoteCard(n) {
  const badgeClass = n.category === "Definition" ? "badge-def" : "badge-sum";
  const saved = isBookmarked("notes", n.id);
  return `
    <article class="card">
      <div class="card-meta">
        <div class="card-meta-left">
          <span class="badge badge-subject">${escapeHtml(n.subject)}</span>
          <span class="badge ${badgeClass}">${escapeHtml(n.category)} · Unit ${n.unit}</span>
        </div>
        <button
          type="button"
          class="bookmark-btn ${saved ? "active" : ""}"
          data-bookmark-type="notes"
          data-bookmark-id="${n.id}"
          aria-pressed="${saved ? "true" : "false"}"
        >${saved ? "★ Saved" : "☆ Bookmark"}</button>
      </div>
      <h3>${escapeHtml(n.topic)}</h3>
      <p class="card-desc">${escapeHtml(n.content)}</p>
    </article>
  `;
}

function bindBookmarkButtons(container) {
  container.querySelectorAll("[data-bookmark-type]").forEach((btn) => {
    btn.addEventListener("click", () => {
      toggleBookmark(btn.dataset.bookmarkType, btn.dataset.bookmarkId);
    });
  });
}

function renderRevisionView() {
  const savedFormulas = state.allFormulas.filter((f) => isBookmarked("formulas", f.id));
  const savedNotes = state.allNotes.filter((n) => isBookmarked("notes", n.id));
  const total = savedFormulas.length + savedNotes.length;

  $("revision-count-label").textContent =
    total === 1 ? "1 bookmarked item" : `${total} bookmarked items`;
  $("clear-bookmarks-btn").classList.toggle("hidden", total === 0);
  $("revision-empty").classList.toggle("hidden", total > 0);

  const fSec = $("revision-formulas-section");
  const fGrid = $("revision-formulas-grid");
  fSec.classList.toggle("hidden", savedFormulas.length === 0);
  fGrid.innerHTML = savedFormulas.map(buildFormulaCard).join("");
  bindCopyButtons(fGrid);
  bindBookmarkButtons(fGrid);

  const nSec = $("revision-notes-section");
  const nGrid = $("revision-notes-grid");
  nSec.classList.toggle("hidden", savedNotes.length === 0);
  nGrid.innerHTML = savedNotes.map(buildNoteCard).join("");
  bindBookmarkButtons(nGrid);
}

async function loadAllForRevision() {
  try {
    const [fRes, nRes] = await Promise.all([
      fetch("/api/formulas?subject=All&unit=0&q="),
      fetch("/api/notes?subject=All&unit=0&q=")
    ]);
    if (fRes.ok) {
      const fData = await fRes.json();
      state.allFormulas = fData.formulas || [];
    }
    if (nRes.ok) {
      const nData = await nRes.json();
      state.allNotes = nData.notes || [];
    }
    updateRevisionBadge();
    renderRevisionView();
  } catch {
    // Ignore background cache error
  }
}

function bindCopyButtons(container) {
  container.querySelectorAll("[data-copy]").forEach((btn) => {
    btn.addEventListener("click", async () => {
      const text = btn.dataset.copy;
      try {
        await navigator.clipboard.writeText(text);
        btn.textContent = "Copied";
        setTimeout(() => {
          btn.textContent = "Copy";
        }, 1200);
      } catch {
        showToast("Could not copy to clipboard.", "error");
      }
    });
  });
}

async function loadSubjects() {
  try {
    const res = await fetch("/api/subjects");
    if (!res.ok) throw new Error("Server error");
    const data = await res.json();

    state.subjects = data.subjects;
    $("stat-formulas").textContent = data.totalFormulas;
    $("stat-notes").textContent = data.totalNotes;

    renderSubjectChips("formula-subject-chips", state.formulaSubject, selectFormulaSubject);
    renderSubjectChips("note-subject-chips", state.noteSubject, selectNoteSubject);
    renderSubjectsGrid();
    populateSubjectSelect();
  } catch {
    showToast("Could not load subjects.", "error");
  }
}

async function loadFormulas() {
  const q = $("formula-keyword").value.trim();
  const unit = $("formula-unit-select").value;
  $("clear-formula-search").classList.toggle("hidden", q.length === 0);

  const params = new URLSearchParams({
    subject: state.formulaSubject,
    unit,
    q
  });

  try {
    const res = await fetch(`/api/formulas?${params.toString()}`);
    if (!res.ok) throw new Error("Failed to load formulas");
    const data = await res.json();

    const list = data.formulas || [];
    const related = data.related || [];
    $("formula-count-label").textContent =
      list.length === 1 ? "Showing 1 formula" : `Showing ${list.length} formulas`;

    const grid = $("formula-results");
    if (list.length === 0) {
      grid.innerHTML = `
        <div class="empty-state">
          <strong>No matching formulas found</strong>
          Try a broader keyword or switch to All Subjects / All Units.
        </div>
      `;
    } else {
      grid.innerHTML = list.map(buildFormulaCard).join("");
      bindCopyButtons(grid);
      bindBookmarkButtons(grid);
    }

    const relSection = $("related-section");
    const relGrid = $("related-results");
    if (related.length > 0) {
      relSection.classList.remove("hidden");
      relGrid.innerHTML = related.map(buildFormulaCard).join("");
      bindCopyButtons(relGrid);
      bindBookmarkButtons(relGrid);
    } else {
      relSection.classList.add("hidden");
      relGrid.innerHTML = "";
    }
  } catch {
    showToast("Failed to fetch formulas.", "error");
  }
}

async function loadNotes() {
  const q = $("note-keyword").value.trim();
  const unit = $("note-unit-select").value;
  $("clear-note-search").classList.toggle("hidden", q.length === 0);

  const params = new URLSearchParams({
    subject: state.noteSubject,
    unit,
    q
  });

  try {
    const res = await fetch(`/api/notes?${params.toString()}`);
    if (!res.ok) throw new Error("Failed to load notes");
    const data = await res.json();

    const list = data.notes || [];
    $("note-count-label").textContent =
      list.length === 1 ? "Showing 1 note" : `Showing ${list.length} notes`;

    const grid = $("note-results");
    if (list.length === 0) {
      grid.innerHTML = `
        <div class="empty-state">
          <strong>No notes found</strong>
          Try another subject, unit, or keyword.
        </div>
      `;
    } else {
      grid.innerHTML = list.map(buildNoteCard).join("");
      bindBookmarkButtons(grid);
    }
  } catch {
    showToast("Failed to fetch notes.", "error");
  }
}

function selectFormulaSubject(subject) {
  state.formulaSubject = subject;
  renderSubjectChips("formula-subject-chips", state.formulaSubject, selectFormulaSubject);
  loadFormulas();
}

function selectNoteSubject(subject) {
  state.noteSubject = subject;
  renderSubjectChips("note-subject-chips", state.noteSubject, selectNoteSubject);
  loadNotes();
}

function setCategoryMode(cat) {
  $("entry-category").value = cat;
  document.querySelectorAll(".seg-btn").forEach((b) => {
    b.classList.toggle("active", b.dataset.cat === cat);
  });

  const isFormula = cat === "Formula";
  $("expression-field").classList.toggle("hidden", !isFormula);
  $("entry-expression").required = isFormula;
  $("content-label").textContent = isFormula
    ? "Short Explanation"
    : `${cat} Content`;
  $("entry-content").placeholder = isFormula
    ? "Write a concise exam-ready explanation…"
    : `Write a clear ${cat.toLowerCase()} for quick revision…`;
  $("entry-content").maxLength = isFormula ? 295 : 495;
}

async function handleAddSubmit(e) {
  e.preventDefault();
  const category = $("entry-category").value;
  const subject = $("entry-subject").value;
  const unit = $("entry-unit").value;
  const topic = $("entry-topic").value.trim();
  const expression = $("entry-expression").value.trim();
  const content = $("entry-content").value.trim();

  if (!topic || !content || (category === "Formula" && !expression)) {
    showToast("Please fill in all required fields.", "error");
    return;
  }

  const isFormula = category === "Formula";
  const endpoint = isFormula ? "/api/formulas" : "/api/notes";
  const body = isFormula
    ? new URLSearchParams({ subject, unit, topic, expression, explanation: content })
    : new URLSearchParams({ subject, unit, topic, category, content });

  try {
    const res = await fetch(endpoint, {
      method: "POST",
      headers: { "Content-Type": "application/x-www-form-urlencoded; charset=UTF-8" },
      body: body.toString()
    });
    const data = await res.json();
    if (!res.ok) {
      showToast(data.error || "Failed to save entry.", "error");
      return;
    }

    $("add-form").reset();
    setCategoryMode(category);
    showToast(
      isFormula
        ? "Formula saved permanently to formulas.txt!"
        : `${category} saved permanently to notes.txt!`,
      "success"
    );

    await loadSubjects();
    await loadAllForRevision();
    await loadFormulas();
    await loadNotes();
    switchView(isFormula ? "search" : "notes");
  } catch {
    showToast("Could not save entry.", "error");
  }
}

function initTheme() {
  const saved = localStorage.getItem("sv-theme");
  if (saved === "dark") {
    document.body.classList.add("dark");
    $("theme-toggle").textContent = "Switch to Light Mode";
  }
  $("theme-toggle").addEventListener("click", () => {
    const dark = document.body.classList.toggle("dark");
    localStorage.setItem("sv-theme", dark ? "dark" : "light");
    $("theme-toggle").textContent = dark ? "Switch to Light Mode" : "Switch to Dark Mode";
  });
}

function init() {
  initTheme();

  document.querySelectorAll(".nav-item").forEach((btn) => {
    btn.addEventListener("click", () => switchView(btn.dataset.view));
  });
  $("quick-add-btn").addEventListener("click", () => switchView("add"));

  let formulaTimer;
  $("formula-keyword").addEventListener("input", () => {
    clearTimeout(formulaTimer);
    formulaTimer = setTimeout(loadFormulas, 120);
  });
  $("formula-unit-select").addEventListener("change", loadFormulas);
  $("clear-formula-search").addEventListener("click", () => {
    $("formula-keyword").value = "";
    loadFormulas();
    $("formula-keyword").focus();
  });

  let noteTimer;
  $("note-keyword").addEventListener("input", () => {
    clearTimeout(noteTimer);
    noteTimer = setTimeout(loadNotes, 120);
  });
  $("note-unit-select").addEventListener("change", loadNotes);
  $("clear-note-search").addEventListener("click", () => {
    $("note-keyword").value = "";
    loadNotes();
    $("note-keyword").focus();
  });

  document.querySelectorAll(".seg-btn").forEach((btn) => {
    btn.addEventListener("click", () => setCategoryMode(btn.dataset.cat));
  });
  $("add-form").addEventListener("submit", handleAddSubmit);

  $("clear-bookmarks-btn").addEventListener("click", () => {
    state.bookmarks = { formulas: [], notes: [] };
    saveBookmarks();
    refreshBookmarkButtons();
    renderRevisionView();
    showToast("Cleared all bookmarks.", "success");
  });

  updateRevisionBadge();
  loadSubjects().then(() => {
    loadAllForRevision();
    loadFormulas();
    loadNotes();
  });
}

document.addEventListener("DOMContentLoaded", init);
