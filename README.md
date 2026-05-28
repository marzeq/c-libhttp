This is a tiny evening-length experiment to see how far I can push the C preprocessor in a HTTP library to achieve
the ergonomics of libraries in high-level languages.

Of course, pushing this even further would result in absolute macro-hell, so this is just a proof of concept to see how far we can go without it. The goal was to be able to write code like this:

```c
#include "httplib.h"

int main(void) {
  SERVE(8080,
    GET("/", req, res, {
      response_text(res, "Hello, world!");
    })

    GET("/json", req, res, {
      response_json(res, "{\"message\":\"hello\"}");
    })

    POST("/users", req, res, {
      res->status_code = HTTP_CREATED;
      response_text(res, "User created");
    })
  );

  return 0;
}
```

(Yes, you can actually compile this code right now, `cc -o server server.c` if you have a C23 compiler, and it will work!)

Compare this to an example using Express in JavaScript:

```javascript
import express from "express"

const app = express()

app.get("/", (req, res) => {
  res.send("Hello, world!")
})

app.get("/json", (req, res) => {
  res.json({ message: "hello" })
})

app.post("/users", (req, res) => {
  res.status(201).send("User created")
})

app.listen(8080)
```

20 lines for C vs 17 lines for JavaScript, not bad!

Again, this is just a fun experiment to see how far we can push the C preprocessor so it lacks many features, and this is not how you should design a robust HTTP library in C anyways.

Additionally, I cheated a bit and vendored-in my [utils.h](https://github.com/marzeq/c-utils) library for string views, builders and dynamic arrays, but it's mine anyways so who cares.
