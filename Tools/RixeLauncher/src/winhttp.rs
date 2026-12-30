//! Windows native TLS transport. No browser engine, external downloader, custom
//! certificate trust, cookies, credentials, or non-HTTPS redirects.
use crate::download::{Response, Transport};
use std::{
    ffi::c_void,
    io::{self, Read},
    ptr::{null, null_mut},
};
use windows_sys::Win32::Networking::WinHttp::*;

pub struct WinHttp;
fn wide(s: &str) -> Vec<u16> {
    s.encode_utf16().chain(Some(0)).collect()
}
fn fail() -> String {
    format!(
        "WinHTTP error {}",
        io::Error::last_os_error()
            .raw_os_error()
            .unwrap_or_default()
    )
}
// Deliberately narrow URL parser for trusted GitHub release paths, not a general browser.
fn split_url(url: &str, initial: bool) -> Result<(&str, &str), String> {
    if url.len() > 16384
        || url
            .bytes()
            .any(|b| b <= 32 || b == 127 || b == b'\\' || b == b'#')
    {
        return Err("invalid download URL".into());
    }
    let s = url.strip_prefix("https://").ok_or("HTTPS required")?;
    let (host, tail) = s.split_once('/').ok_or("missing download path")?;
    let path = &s[host.len()..];
    if host == "github.com" {
        if !path.starts_with("/zouavi/FRAYSHIFT/releases/")
            || tail.contains("..")
            || path.contains('%')
        {
            return Err("non-project release URL refused".into());
        }
    } else if initial
        || !matches!(
            host,
            "release-assets.githubusercontent.com" | "objects.githubusercontent.com"
        )
    {
        return Err("untrusted download host".into());
    }
    Ok((host, path))
}
struct Handle(*mut c_void);
impl Handle {
    fn checked(raw: *mut c_void) -> Result<Self, String> {
        if raw.is_null() {
            Err(fail())
        } else {
            Ok(Self(raw))
        }
    }
}
impl Drop for Handle {
    fn drop(&mut self) {
        unsafe {
            WinHttpCloseHandle(self.0);
        }
    }
}
struct Reader {
    request: Handle,
    _connection: Handle,
    _session: Handle,
}
impl Read for Reader {
    fn read(&mut self, buf: &mut [u8]) -> io::Result<usize> {
        let mut read = 0;
        let len = buf.len().min(u32::MAX as usize) as u32;
        if unsafe { WinHttpReadData(self.request.0, buf.as_mut_ptr().cast(), len, &mut read) } == 0
        {
            return Err(io::Error::last_os_error());
        }
        Ok(read as usize)
    }
}
fn option(h: &Handle, id: u32, v: u32) -> Result<(), String> {
    if unsafe { WinHttpSetOption(h.0, id, (&v as *const u32).cast(), 4) } == 0 {
        Err(fail())
    } else {
        Ok(())
    }
}
fn header(h: &Handle, flag: u32) -> Result<Option<String>, String> {
    let mut n: u32 = 0;
    let ok = unsafe { WinHttpQueryHeaders(h.0, flag, null(), null_mut(), &mut n, null_mut()) };
    if ok == 0 {
        let error = io::Error::last_os_error().raw_os_error();
        if error == Some(12150) {
            return Ok(None);
        }
        if error != Some(122) {
            return Err(fail());
        }
    }
    if n == 0 || n > 32 * 1024 {
        return Err("invalid HTTP header length".into());
    }
    let mut b = vec![0u16; n.div_ceil(2) as usize];
    if unsafe { WinHttpQueryHeaders(h.0, flag, null(), b.as_mut_ptr().cast(), &mut n, null_mut()) }
        == 0
    {
        return Err(fail());
    }
    let len = b.iter().position(|x| *x == 0).unwrap_or(b.len());
    String::from_utf16(&b[..len])
        .map(Some)
        .map_err(|_| "invalid HTTP header".into())
}
fn request(url: &str, offset: u64, initial: bool) -> Result<(u16, Reader), String> {
    let (host, path) = split_url(url, initial)?;
    let session = Handle::checked(unsafe {
        WinHttpOpen(
            wide("FRAYSHIFT Launcher/0.1").as_ptr(),
            WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
            null(),
            null(),
            0,
        )
    })?;
    if unsafe { WinHttpSetTimeouts(session.0, 15_000, 20_000, 30_000, 30_000) } == 0 {
        return Err(fail());
    }
    // TLS 1.2+ and the Windows certificate store; never suppress validation.
    option(
        &session,
        WINHTTP_OPTION_SECURE_PROTOCOLS,
        WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3,
    )?;
    let connection =
        Handle::checked(unsafe { WinHttpConnect(session.0, wide(host).as_ptr(), 443, 0) })?;
    let request = Handle::checked(unsafe {
        WinHttpOpenRequest(
            connection.0,
            wide("GET").as_ptr(),
            wide(path).as_ptr(),
            null(),
            null(),
            null(),
            WINHTTP_FLAG_SECURE | WINHTTP_FLAG_REFRESH,
        )
    })?;
    option(
        &request,
        WINHTTP_OPTION_REDIRECT_POLICY,
        WINHTTP_OPTION_REDIRECT_POLICY_NEVER,
    )?;
    option(
        &request,
        WINHTTP_OPTION_AUTOLOGON_POLICY,
        WINHTTP_AUTOLOGON_SECURITY_LEVEL_HIGH,
    )?;
    let flags = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
    option(&request, WINHTTP_OPTION_DISABLE_FEATURE, flags)?;
    let mut headers = String::from("Accept-Encoding: identity\r\n");
    if offset > 0 {
        headers.push_str(&format!("Range: bytes={offset}-\r\n"));
    }
    let headers = wide(&headers);
    if unsafe { WinHttpSendRequest(request.0, headers.as_ptr(), u32::MAX, null(), 0, 0, 0) } == 0
        || unsafe { WinHttpReceiveResponse(request.0, null_mut()) } == 0
    {
        return Err(fail());
    }
    let mut status: u32 = 0;
    let mut len = 4;
    if unsafe {
        WinHttpQueryHeaders(
            request.0,
            WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            null(),
            (&mut status as *mut u32).cast(),
            &mut len,
            null_mut(),
        )
    } == 0
    {
        return Err(fail());
    }
    Ok((
        status as u16,
        Reader {
            request,
            _connection: connection,
            _session: session,
        },
    ))
}
impl Transport for WinHttp {
    fn get(&self, url: &str, offset: u64) -> Result<Response, String> {
        let mut url = url.to_string();
        for hop in 0..=4 {
            let (status, reader) = request(&url, offset, hop == 0)?;
            if matches!(status, 301 | 302 | 303 | 307 | 308) {
                url = header(&reader.request, WINHTTP_QUERY_LOCATION)?
                    .ok_or("missing redirect destination")?;
                continue;
            }
            if header(&reader.request, WINHTTP_QUERY_CONTENT_ENCODING)?
                .is_some_and(|v| !v.eq_ignore_ascii_case("identity"))
            {
                return Err("unexpected content encoding".into());
            }
            let length = header(&reader.request, WINHTTP_QUERY_CONTENT_LENGTH)?
                .map(|s| s.parse::<u64>().map_err(|_| "invalid Content-Length"))
                .transpose()?;
            let content_range = header(&reader.request, WINHTTP_QUERY_CONTENT_RANGE)?;
            return Ok(Response {
                status,
                length,
                content_range,
                body: Box::new(reader),
            });
        }
        Err("too many release redirects".into())
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn official_urls_only() {
        assert!(
            split_url(
                "https://github.com/zouavi/FRAYSHIFT/releases/download/v1/game.zip",
                true
            )
            .is_ok()
        );
        assert!(
            split_url(
                "https://release-assets.githubusercontent.com/p?sig=test",
                false
            )
            .is_ok()
        );
        for u in [
            "http://github.com/zouavi/FRAYSHIFT/releases/one",
            "https://github.com.evil/zouavi/FRAYSHIFT/releases/one",
            "https://github.com@evil/zouavi/FRAYSHIFT/releases/one",
            "https://github.com:443/zouavi/FRAYSHIFT/releases/one",
            "https://github.com/other/game/releases/one",
            "https://github.com/zouavi/FRAYSHIFT/releases/../bad",
        ] {
            assert!(split_url(u, true).is_err(), "{u}");
        }
        assert!(split_url("https://release-assets.githubusercontent.com/p", true).is_err());
    }
}
