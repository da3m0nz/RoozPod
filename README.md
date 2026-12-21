# RoozPod messages

RoozPod 2 reads `messages.json` from this branch every two hours and shows each new message once, with its notice card (`app/src-tauri/src/messages.rs` on the main branch). Nothing is sent from the computer. People can turn messages off in Settings → About.

```json
{
  "messages": [
    {
      "id": "yalda-1405",
      "title": "یلداتون مبارک",
      "text": "شب یلدا با خوشی بگذرد.",
      "at": "2027-12-21T19:00:00+03:30",
      "until": "2027-12-22T06:00:00+03:30",
      "os": "all"
    }
  ]
}
```

- `id`: unique; a message shows once per computer.
- `at` (optional): not before this time. Write the message in advance and it shows at that moment.
- `until` (optional): not after this time; three days after `at` when left out.
- `os`: `all`, `windows` or `macos`.
