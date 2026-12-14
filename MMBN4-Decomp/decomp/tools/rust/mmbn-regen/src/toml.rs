//! Minimal TOML reader (pure std) for the subset used by config/segments_*.toml:
//! comments, `key = value`, `[[array.of.tables]]`, ints (dec/hex), strings, bools,
//! arrays (multi-line) and inline tables.

#[derive(Debug, Clone)]
pub enum Val {
    Int(i64),
    Str(String),
    Bool(bool),
    Arr(Vec<Val>),
    Table(Vec<(String, Val)>),
}

impl Val {
    pub fn get(&self, k: &str) -> Option<&Val> {
        match self {
            Val::Table(t) => t.iter().find(|(n, _)| n == k).map(|(_, v)| v),
            _ => None,
        }
    }
    pub fn int(&self) -> Option<i64> {
        if let Val::Int(i) = self { Some(*i) } else { None }
    }
    pub fn str(&self) -> Option<&str> {
        if let Val::Str(s) = self { Some(s) } else { None }
    }
    pub fn boolean(&self) -> Option<bool> {
        if let Val::Bool(b) = self { Some(*b) } else { None }
    }
    pub fn arr(&self) -> &[Val] {
        if let Val::Arr(a) = self { a } else { &[] }
    }
}

struct P<'a> {
    s: &'a [u8],
    i: usize,
}

impl<'a> P<'a> {
    fn ws(&mut self, newlines: bool) {
        while self.i < self.s.len() {
            match self.s[self.i] {
                b' ' | b'\t' | b'\r' => self.i += 1,
                b'\n' if newlines => self.i += 1,
                b'#' => {
                    while self.i < self.s.len() && self.s[self.i] != b'\n' {
                        self.i += 1;
                    }
                }
                _ => break,
            }
        }
    }
    fn key(&mut self) -> Result<String, String> {
        let st = self.i;
        while self.i < self.s.len()
            && (self.s[self.i].is_ascii_alphanumeric() || self.s[self.i] == b'_' || self.s[self.i] == b'-')
        {
            self.i += 1;
        }
        if st == self.i {
            return Err(format!("toml: bad key at byte {}", st));
        }
        Ok(String::from_utf8_lossy(&self.s[st..self.i]).into_owned())
    }
    fn value(&mut self) -> Result<Val, String> {
        self.ws(true);
        let c = *self.s.get(self.i).ok_or("toml: eof in value")?;
        match c {
            b'"' => {
                self.i += 1;
                let mut out = Vec::new();
                while self.i < self.s.len() && self.s[self.i] != b'"' {
                    if self.s[self.i] == b'\\' {
                        self.i += 1;
                        let e = self.s[self.i];
                        out.push(match e {
                            b'n' => b'\n',
                            b't' => b'\t',
                            o => o,
                        });
                    } else {
                        out.push(self.s[self.i]);
                    }
                    self.i += 1;
                }
                self.i += 1;
                Ok(Val::Str(String::from_utf8_lossy(&out).into_owned()))
            }
            b'[' => {
                self.i += 1;
                let mut v = Vec::new();
                loop {
                    self.ws(true);
                    if self.s[self.i] == b']' {
                        self.i += 1;
                        break;
                    }
                    v.push(self.value()?);
                    self.ws(true);
                    if self.s[self.i] == b',' {
                        self.i += 1;
                    }
                }
                Ok(Val::Arr(v))
            }
            b'{' => {
                self.i += 1;
                let mut t = Vec::new();
                loop {
                    self.ws(true);
                    if self.s[self.i] == b'}' {
                        self.i += 1;
                        break;
                    }
                    let k = self.key()?;
                    self.ws(false);
                    if self.s[self.i] != b'=' {
                        return Err("toml: expected = in inline table".into());
                    }
                    self.i += 1;
                    let v = self.value()?;
                    t.push((k, v));
                    self.ws(true);
                    if self.s[self.i] == b',' {
                        self.i += 1;
                    }
                }
                Ok(Val::Table(t))
            }
            _ => {
                let st = self.i;
                while self.i < self.s.len()
                    && !matches!(self.s[self.i], b',' | b']' | b'}' | b'\n' | b'#' | b' ' | b'\t' | b'\r')
                {
                    self.i += 1;
                }
                let tok = std::str::from_utf8(&self.s[st..self.i]).unwrap().replace('_', "");
                if tok == "true" {
                    return Ok(Val::Bool(true));
                }
                if tok == "false" {
                    return Ok(Val::Bool(false));
                }
                let (neg, t) = match tok.strip_prefix('-') {
                    Some(r) => (true, r.to_string()),
                    None => (false, tok.trim_start_matches('+').to_string()),
                };
                let n = if let Some(h) = t.strip_prefix("0x") {
                    i64::from_str_radix(h, 16)
                } else {
                    t.parse::<i64>()
                }
                .map_err(|_| format!("toml: bad value {tok:?}"))?;
                Ok(Val::Int(if neg { -n } else { n }))
            }
        }
    }
}

/// Parse a document; returns (top-level table, arrays of tables by name).
pub fn parse(text: &str) -> Result<(Val, Vec<(String, Vec<Val>)>), String> {
    let mut p = P { s: text.as_bytes(), i: 0 };
    let mut top: Vec<(String, Val)> = Vec::new();
    let mut arrays: Vec<(String, Vec<Val>)> = Vec::new();
    let mut cur: Option<(usize, Vec<(String, Val)>)> = None;
    fn flush(arrays: &mut Vec<(String, Vec<Val>)>, cur: &mut Option<(usize, Vec<(String, Val)>)>) {
        if let Some((ai, t)) = cur.take() {
            arrays[ai].1.push(Val::Table(t));
        }
    }
    loop {
        p.ws(true);
        if p.i >= p.s.len() {
            break;
        }
        if p.s[p.i] == b'[' {
            if p.s.get(p.i + 1) != Some(&b'[') {
                return Err("toml: only [[array]] tables supported".into());
            }
            p.i += 2;
            let st = p.i;
            while p.s[p.i] != b']' {
                p.i += 1;
            }
            let name = String::from_utf8_lossy(&p.s[st..p.i]).trim().to_string();
            p.i += 2;
            flush(&mut arrays, &mut cur);
            let ai = match arrays.iter().position(|(n, _)| *n == name) {
                Some(x) => x,
                None => {
                    arrays.push((name, Vec::new()));
                    arrays.len() - 1
                }
            };
            cur = Some((ai, Vec::new()));
            continue;
        }
        let k = p.key()?;
        p.ws(false);
        if p.s.get(p.i) != Some(&b'=') {
            return Err(format!("toml: expected '=' after key {k}"));
        }
        p.i += 1;
        let v = p.value()?;
        match cur.as_mut() {
            Some((_, t)) => t.push((k, v)),
            None => top.push((k, v)),
        }
    }
    flush(&mut arrays, &mut cur);
    Ok((Val::Table(top), arrays))
}
