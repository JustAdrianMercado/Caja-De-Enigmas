"""Adaptador mínimo de PutItem, con la tabla boto3 inyectable."""

from botocore.exceptions import ClientError


class RepositorioHistorico:
    """Escribe un ítem sin lecturas previas ni cambios al esquema de claves."""

    def __init__(self, tabla):
        self.tabla = tabla

    def guardar(self, item):
        """Preserva el primer visto de una clave v3 y la conducta previa de P4."""
        if "seq" not in item:
            self.tabla.put_item(Item=item)
            return True
        try:
            self.tabla.put_item(
                Item=item, ConditionExpression="attribute_not_exists(thingName)"
            )
        except ClientError as error:
            if error.response["Error"]["Code"] == "ConditionalCheckFailedException":
                return False
            raise
        return True
