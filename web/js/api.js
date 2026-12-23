// Talks to the grill's JSON API. Paths are relative, so the dev server can proxy or mock them.
const Api = (() => {
  // The grill's own sentence when it reads as plain language (capital first, no code words),
  // otherwise a sentence for the status
  function errorText(status, text) {
    const sentence = typeof text === "string" ? text.trim() : "";
    const codeWords = /json|deserializ|pars(e|ing)|null|undefined|exception|header|content-type|\bbody\b|[_{}\[\]<>]/i;
    if (/^[A-Z][^\n]*[a-z]$/.test(sentence) && /\s/.test(sentence) && !codeWords.test(sentence)) return sentence;
    if (status === 401) return "Wrong admin password";
    if (status === 409 || status >= 500) return "The grill is busy, try again";
    return "Could not save";
  }

  async function request(path, options, timeoutMs) {
    const controller = new AbortController();
    const timer = setTimeout(() => controller.abort(), timeoutMs);
    try {
      const response = await fetch(path, { ...options, signal: controller.signal, cache: "no-store" });
      const text = await response.text();
      let body = null;
      if (text) {
        try { body = JSON.parse(text); } catch (error) { body = null; }
      }
      if (!response.ok) {
        const error = new Error(errorText(response.status, body && body.error));
        error.status = response.status;
        error.body = body;
        throw error;
      }
      return body;
    } catch (error) {
      if (error.name === "AbortError") {
        const timeout = new Error("The grill didn't answer in time");
        timeout.timeout = true;
        throw timeout;
      }
      if (error instanceof TypeError) throw new Error("Can't reach the grill");
      throw error;
    } finally {
      clearTimeout(timer);
    }
  }

  function get(path, timeoutMs = 3000) {
    return request(path, {}, timeoutMs);
  }

  // Basic auth with user admin, the password utf-8 encoded
  function adminAuthorization(password) {
    const credentials = new TextEncoder().encode("admin:" + password);
    return "Basic " + btoa(String.fromCharCode(...credentials));
  }

  // password: the current admin password, needed to change or remove it
  function post(path, data, timeoutMs = 5000, password = "") {
    const headers = { "Content-Type": "application/json" };
    if (password) headers.Authorization = adminAuthorization(password);
    return request(path, {
      method: "POST",
      headers,
      body: JSON.stringify(data),
    }, timeoutMs);
  }

  // Firmware upload with progress. XMLHttpRequest because fetch can't report upload progress.
  function upload(path, file, password, onProgress) {
    return new Promise((resolve, reject) => {
      const xhr = new XMLHttpRequest();
      xhr.open("POST", path);
      xhr.timeout = 180000;
      xhr.setRequestHeader("X-Grilly-Update", "1");
      if (password) xhr.setRequestHeader("Authorization", adminAuthorization(password));
      xhr.upload.onprogress = (event) => { if (event.lengthComputable) onProgress(event.loaded / event.total); };
      xhr.onload = () => {
        let body = null;
        try { body = JSON.parse(xhr.responseText); } catch (error) { body = null; }
        if (xhr.status === 200) resolve(body);
        else reject(new Error(errorText(xhr.status, body && body.error)));
      };
      xhr.onerror = () => reject(new Error("The upload was interrupted"));
      xhr.ontimeout = () => reject(new Error("The upload took too long"));
      const form = new FormData();
      form.append("firmware", file, file.name);
      xhr.send(form);
    });
  }

  return { get, post, upload, errorText };
})();

if (typeof module === "object" && module.exports) module.exports = { errorText: Api.errorText };
